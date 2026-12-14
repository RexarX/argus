#include <nostd/thread_pool.hpp>

#include <nostd/assert.hpp>
#include <nostd/atomic.hpp>
#include <nostd/mem/aligned_alloc.hpp>
#include <nostd/mem/allocator.hpp>
#include <nostd/mem/common.hpp>
#include <nostd/queue.hpp>
#include <nostd/sync.hpp>
#include <nostd/thread.hpp>
#include <nostd/time.hpp>
#include <nostd/types.hpp>

namespace nostd {

#if defined(__aarch64__) || defined(_M_ARM64) || defined(_M_ARM64EC)
static constexpr usize THREAD_POOL_CACHE_LINE = 128;
#else
static constexpr usize THREAD_POOL_CACHE_LINE = 64;
#endif
static constexpr usize WORK_DEQUE_CAPACITY = 256;

#if defined(_MSC_VER) && !defined(__clang__)
#pragma warning(push)
#pragma warning(disable : 4324) // Intentional cache-line padding.
#endif

// Workers pop their newest items and steal their peers' oldest items.
struct Work_Deque {
    alignas(THREAD_POOL_CACHE_LINE) Mutex mutex;
    usize top                                                       = 0;
    usize bottom                                                    = 0;
    alignas(THREAD_POOL_CACHE_LINE) Work slots[WORK_DEQUE_CAPACITY] = {};
};

#if defined(_MSC_VER) && !defined(__clang__)
#pragma warning(pop)
#endif

struct Pool_Worker {
    Work_Deque deque;
    Thread thread;
    Thread_Pool_State *pool = nullptr;
    u32 index               = 0;
    u32 next_victim         = 0;
    u32 local_items         = 0;
};

struct Thread_Pool_State {
    // The pool allocates this state on a cache-line boundary.
    alignas(8) u64 status_and_pending = 0;
    Pool_Worker *workers              = nullptr;
    Mutex idle_mutex;
    Condition_Variable idle;
    Semaphore available;
    Mutex inbox_mutex;
    Queue<Work> inbox;
    u32 worker_count                  = 0;
    bool inbox_ready                  = false;
};

namespace {

thread_local Pool_Worker *g_worker = nullptr;

// Store the status and count together so the last completion cannot overwrite STOPPING.
constexpr u64 POOL_STATUS_MASK    = 3;
constexpr u64 POOL_PENDING_SHIFT = 2;
static_assert(static_cast<u64>(Thread_Pool_Status::STOPPING) == POOL_STATUS_MASK,
              "Stopping must set both status bits");

[[nodiscard]] constexpr u64 pack_pool_status(Thread_Pool_Status status, u64 pending) noexcept {
    return (pending << POOL_PENDING_SHIFT) | static_cast<u64>(status);
}

[[nodiscard]] constexpr Thread_Pool_Status unpack_pool_status(u64 packed) noexcept {
    return static_cast<Thread_Pool_Status>(packed & POOL_STATUS_MASK);
}

[[nodiscard]] bool is_stopping(Thread_Pool_State *state) noexcept {
    return unpack_pool_status(atomic_load(&state->status_and_pending, Memory_Order::ACQUIRE)) ==
            Thread_Pool_Status::STOPPING;
}

[[nodiscard]] bool try_push_work(Work_Deque *deque, Thread_Pool_State *state, Work work) noexcept {
    lock(&deque->mutex);
    const bool room = !is_stopping(state) &&
            deque->bottom - deque->top < WORK_DEQUE_CAPACITY;
    if (room) {
        deque->slots[deque->bottom & (WORK_DEQUE_CAPACITY - 1)] = work;
        deque->bottom += 1;
    }
    unlock(&deque->mutex);
    return room;
}

[[nodiscard]] Work pop_work(Work_Deque *deque) noexcept {
    lock(&deque->mutex);
    Work work{};
    if (deque->top != deque->bottom) {
        deque->bottom -= 1;
        work = deque->slots[deque->bottom & (WORK_DEQUE_CAPACITY - 1)];
    }
    unlock(&deque->mutex);
    return work;
}

[[nodiscard]] Work steal_work(Work_Deque *deque) noexcept {
    lock(&deque->mutex);
    Work work{};
    if (deque->top != deque->bottom) {
        work = deque->slots[deque->top & (WORK_DEQUE_CAPACITY - 1)];
        deque->top += 1;
    }
    unlock(&deque->mutex);
    return work;
}

[[nodiscard]] bool enqueue_inbox(Thread_Pool_State *state, Work work) noexcept {
    lock(&state->inbox_mutex);
    if (is_stopping(state)) {
        unlock(&state->inbox_mutex);
        return false;
    }
    auto *inbox = &state->inbox;
    bool room   = inbox->size < inbox->capacity;
    if (!room) {
        const usize capacity = grow_capacity(inbox->capacity, inbox->size + 1, QUEUE_MIN_CAPACITY);
        room = try_reserve(inbox, capacity);
    }
    if (room) {
        push(inbox, work);
        if (inbox->size == 1) atomic_store(&state->inbox_ready, true, Memory_Order::RELEASE);
    }
    unlock(&state->inbox_mutex);
    return room;
}

[[nodiscard]] Work take_inbox(Thread_Pool_State *state, bool check_hint = true) noexcept {
    if (check_hint && !atomic_load(&state->inbox_ready, Memory_Order::ACQUIRE)) return {};
    lock(&state->inbox_mutex);
    const auto item = try_pop(&state->inbox);
    if (item.popped && is_empty(state->inbox)) atomic_store(&state->inbox_ready, false, Memory_Order::RELEASE);
    unlock(&state->inbox_mutex);
    return item.value;
}

[[nodiscard]] Work take_work(Pool_Worker *worker) noexcept {
    constexpr u32 LOCAL_WORK_LIMIT = 16;
    auto *state = worker->pool;
    if (worker->local_items == LOCAL_WORK_LIMIT) {
        // Give outside submissions and overflow a turn under a busy local queue.
        worker->local_items = 0;
        if (const Work work = take_inbox(state); work.proc != nullptr) return work;
    }
    if (const Work work = pop_work(&worker->deque); work.proc != nullptr) {
        worker->local_items += 1;
        return work;
    }
    if (const Work work = take_inbox(state); work.proc != nullptr) return work;

    for (u32 attempt = 0; attempt < state->worker_count; attempt += 1) {
        const u32 victim = worker->next_victim;
        worker->next_victim += 1;
        if (worker->next_victim == state->worker_count) worker->next_victim = 0;
        if (victim == worker->index) continue;
        if (const Work work = steal_work(&state->workers[victim].deque); work.proc != nullptr) return work;
    }
    return {};
}

void finish_work(Thread_Pool_State *state) noexcept {
    u64 previous = atomic_load(&state->status_and_pending, Memory_Order::RELAXED);
    u64 pending  = 0;
    do {
        NOSTD_ASSERT((previous >> POOL_PENDING_SHIFT) != 0);
        pending = (previous >> POOL_PENDING_SHIFT) - 1;
        const auto status = unpack_pool_status(previous);
        const auto next = pending == 0 && status == Thread_Pool_Status::RUNNING ? Thread_Pool_Status::IDLE : status;
        if (atomic_compare_exchange_weak(&state->status_and_pending, &previous,
                pack_pool_status(next, pending), Memory_Order::ACQ_REL, Memory_Order::RELAXED)) break;
    } while (true);

    if (pending == 0) {
        lock(&state->idle_mutex);
        wake_all(&state->idle);
        unlock(&state->idle_mutex);
    }
}

[[nodiscard]] constexpr bool is_in_flight(Work_Status status) noexcept {
    return status == Work_Status::QUEUED || status == Work_Status::RUNNING || status == Work_Status::CANCEL_REQUESTED;
}

// The caller holds the handle mutex.
void complete_work_handle(Work_Handle *handle, Work_Status status) noexcept {
    handle->pool   = nullptr;
    handle->status = status;
    wake_all(&handle->condition);
}

void run_work_handle(void *data) noexcept {
    auto *handle = static_cast<Work_Handle *>(data);
    lock(&handle->mutex);
    NOSTD_ASSERT(handle->status == Work_Status::QUEUED || handle->status == Work_Status::CANCEL_REQUESTED);
    const bool run = handle->status == Work_Status::QUEUED && !is_stopping(handle->pool);
    if (run) {
        handle->status = Work_Status::RUNNING;
        unlock(&handle->mutex);
        handle->work.proc(handle->work.data);
        lock(&handle->mutex);
    }

    complete_work_handle(handle, run ? Work_Status::COMPLETED : Work_Status::CANCELED);
    unlock(&handle->mutex);
}

void discard_work(Thread_Pool_State *state, Work work) noexcept {
    if (work.proc == run_work_handle) {
        auto *handle = static_cast<Work_Handle *>(work.data);
        lock(&handle->mutex);
        complete_work_handle(handle, Work_Status::CANCELED);
        unlock(&handle->mutex);
    }
    finish_work(state);
}

void discard_queued_items(Thread_Pool_State *state) noexcept {
    // Take the lock even if the hint is empty to synchronize with publication.
    for (Work work = take_inbox(state, false); work.proc != nullptr; work = take_inbox(state, false)) {
        discard_work(state, work);
    }
    for (u32 index = 0; index < state->worker_count; index += 1) {
        auto *deque = &state->workers[index].deque;
        for (Work work = pop_work(deque); work.proc != nullptr; work = pop_work(deque)) {
            discard_work(state, work);
        }
    }
}

void run_worker(void *data) noexcept {
    auto *worker = static_cast<Pool_Worker *>(data);
    auto *state  = worker->pool;
    g_worker     = worker;

    while (true) {
        wait(&state->available);
        if (is_stopping(state)) break;

        // A scan can race with publication. Retry with the permit already held.
        Work work = take_work(worker);
        while (work.proc == nullptr && !is_stopping(state)) {
            yield_thread();
            work = take_work(worker);
        }
        if (work.proc == nullptr) break;
        if (is_stopping(state)) {
            discard_work(state, work);
            break;
        }
        work.proc(work.data);
        finish_work(state);
    }
    g_worker = nullptr;
}

void stop_workers(Thread_Pool_State *state, u32 started) noexcept {
    // STOPPING sets both status bits and leaves the pending count intact.
    atomic_or(&state->status_and_pending, static_cast<u64>(Thread_Pool_Status::STOPPING), Memory_Order::RELEASE);
    for (u32 index = 0; index < started; index += 1) {
        signal(&state->available);
    }
    discard_queued_items(state);
    for (u32 index = 0; index < started; index += 1) {
        join(&state->workers[index].thread);
    }
    for (u32 index = 0; index < state->worker_count; index += 1) {
        destroy(&state->workers[index].deque.mutex);
    }
    destroy(&state->inbox);
    destroy(&state->inbox_mutex);
    destroy(&state->idle);
    destroy(&state->idle_mutex);
    destroy(&state->available);
    free(HEAP_ALLOCATOR, state->workers);
    free(HEAP_ALLOCATOR, state);
}

} // namespace

bool init(Thread_Pool *pool, u32 worker_count) noexcept {
    NOSTD_ASSERT(pool != nullptr && pool->state == nullptr);
    NOSTD_ASSERT(worker_count != 0 && worker_count < static_cast<u32>(S32_MAX));
    if (worker_count == 0 || worker_count >= static_cast<u32>(S32_MAX)) return false;

    auto *state = static_cast<Thread_Pool_State *>(
            allocate(HEAP_ALLOCATOR, sizeof(Thread_Pool_State), THREAD_POOL_CACHE_LINE));
    if (state == nullptr) [[unlikely]] {
        return false;
    }
    state->workers = allocate_array<Pool_Worker>(HEAP_ALLOCATOR, worker_count);
    if (state->workers == nullptr) [[unlikely]] {
        free(HEAP_ALLOCATOR, state);
        return false;
    }

    state->worker_count       = worker_count;
    state->status_and_pending = pack_pool_status(Thread_Pool_Status::IDLE, 0);
    state->inbox.allocator    = HEAP_ALLOCATOR;
    init(&state->available);
    init(&state->idle_mutex);
    init(&state->idle);
    init(&state->inbox_mutex);
    for (u32 index = 0; index < worker_count; index += 1) {
        init(&state->workers[index].deque.mutex);
    }
    for (u32 index = 0; index < worker_count; index += 1) {
        auto *worker        = &state->workers[index];
        worker->pool        = state;
        worker->index       = index;
        worker->next_victim = index + 1 == worker_count ? 0 : index + 1;
        if (!init(&worker->thread, run_worker, worker)) [[unlikely]] {
            stop_workers(state, index);
            return false;
        }
    }
    pool->state = state;
    return true;
}

void destroy(Thread_Pool *pool) noexcept {
    NOSTD_ASSERT(pool != nullptr && pool->state != nullptr);

    wait_for_idle(pool);
    stop(pool);
}

void stop(Thread_Pool *pool) noexcept {
    NOSTD_ASSERT(pool != nullptr && pool->state != nullptr);
    NOSTD_ASSERT(g_worker == nullptr || g_worker->pool != pool->state);
    stop_workers(pool->state, pool->state->worker_count);
    pool->state = nullptr;
}

bool submit(Thread_Pool *pool, Work work) noexcept {
    NOSTD_ASSERT(pool != nullptr && pool->state != nullptr);
    NOSTD_ASSERT(work.proc != nullptr);
    if (work.proc == nullptr) return false;
    auto *state = pool->state;
    // Reserve room in the semaphore for one shutdown wake per worker.
    const u64 limit = static_cast<u64>(S32_MAX) - state->worker_count;
    u64 previous    = atomic_load(&state->status_and_pending, Memory_Order::RELAXED);
    while (true) {
        const u64 pending = previous >> POOL_PENDING_SHIFT;
        if (unpack_pool_status(previous) == Thread_Pool_Status::STOPPING || pending >= limit) return false;
        if (atomic_compare_exchange_weak(&state->status_and_pending, &previous,
                pack_pool_status(Thread_Pool_Status::RUNNING, pending + 1),
                Memory_Order::RELAXED, Memory_Order::RELAXED)) break;
    }

    const bool local = g_worker != nullptr && g_worker->pool == state &&
            try_push_work(&g_worker->deque, state, work);
    if (!local && !enqueue_inbox(state, work)) [[unlikely]] {
        finish_work(state);
        return false;
    }
    signal(&state->available);
    return true;
}

void wait_for_idle(Thread_Pool *pool) noexcept {
    NOSTD_ASSERT(pool != nullptr && pool->state != nullptr);
    auto *state = pool->state;
    NOSTD_ASSERT(g_worker == nullptr || g_worker->pool != state);

    lock(&state->idle_mutex);
    while (get_pending_work_count(*pool) != 0) {
        wait(&state->idle, &state->idle_mutex);
    }
    unlock(&state->idle_mutex);
}

bool is_idle(const Thread_Pool &pool) noexcept {
    return get_pending_work_count(pool) == 0;
}

Thread_Pool_Status get_status(const Thread_Pool &pool) noexcept {
    if (pool.state == nullptr) return Thread_Pool_Status::IDLE;
    return unpack_pool_status(atomic_load(&pool.state->status_and_pending, Memory_Order::ACQUIRE));
}

bool is_stop_requested(const Thread_Pool &pool) noexcept {
    const auto status = get_status(pool);
    return pool.state == nullptr || status == Thread_Pool_Status::STOPPING;
}

u32 get_worker_count(const Thread_Pool &pool) noexcept {
    return pool.state == nullptr ? 0 : pool.state->worker_count;
}

u64 get_pending_work_count(const Thread_Pool &pool) noexcept {
    if (pool.state == nullptr) return 0;
    return atomic_load(&pool.state->status_and_pending, Memory_Order::ACQUIRE) >> POOL_PENDING_SHIFT;
}

void init(Work_Handle *handle, Work work) noexcept {
    NOSTD_ASSERT(handle != nullptr && handle->status == Work_Status::EMPTY);
    NOSTD_ASSERT(work.proc != nullptr);

    init(&handle->mutex);
    init(&handle->condition);
    handle->work   = work;
    handle->status = Work_Status::READY;
}

void destroy(Work_Handle *handle) noexcept {
    NOSTD_ASSERT(handle != nullptr && handle->mutex.initialized);
    if (is_in_flight(get_work_status(handle))) [[unlikely]] {
        NOSTD_ASSERT(false, "Cannot destroy an active work handle!");
        return;
    }

    destroy(&handle->condition);
    destroy(&handle->mutex);
    *handle = {};
}

bool submit(Thread_Pool *pool, Work_Handle *handle) noexcept {
    NOSTD_ASSERT(pool != nullptr && pool->state != nullptr);
    NOSTD_ASSERT(handle != nullptr && handle->mutex.initialized);

    lock(&handle->mutex);
    if (handle->status != Work_Status::READY) {
        unlock(&handle->mutex);
        return false;
    }
    const bool submitted = submit(pool, Work{.proc = run_work_handle, .data = handle});
    if (submitted) {
        handle->pool   = pool->state;
        handle->status = Work_Status::QUEUED;
    }
    unlock(&handle->mutex);
    return submitted;
}

bool cancel(Work_Handle *handle) noexcept {
    NOSTD_ASSERT(handle != nullptr && handle->mutex.initialized);

    lock(&handle->mutex);
    const bool queued = handle->status == Work_Status::QUEUED;
    if (queued) handle->status = Work_Status::CANCEL_REQUESTED;
    unlock(&handle->mutex);
    return queued;
}

Work_Status wait(Work_Handle *handle) noexcept {
    NOSTD_ASSERT(handle != nullptr && handle->mutex.initialized);

    lock(&handle->mutex);
    if (g_worker != nullptr && g_worker->pool == handle->pool) [[unlikely]] {
        NOSTD_ASSERT(false, "Cannot wait on work from its own pool!");
    } else {
        while (is_in_flight(handle->status)) {
            wait(&handle->condition, &handle->mutex);
        }
    }
    const Work_Status status = handle->status;
    unlock(&handle->mutex);
    return status;
}

Work_Status wait_for(Work_Handle *handle, Duration duration) noexcept {
    const Monotonic_Time now = now_monotonic();
    if (duration.nanoseconds <= 0) return wait_until(handle, now);
    if (now.nanoseconds > S64_MAX - duration.nanoseconds) return wait_until(handle, {S64_MAX});
    return wait_until(handle, now + duration);
}

Work_Status wait_until(Work_Handle *handle, Monotonic_Time deadline) noexcept {
    NOSTD_ASSERT(handle != nullptr && handle->mutex.initialized);

    lock(&handle->mutex);
    if (g_worker != nullptr && g_worker->pool == handle->pool) [[unlikely]] {
        NOSTD_ASSERT(false, "Cannot wait on work from its own pool!");
    } else {
        while (is_in_flight(handle->status) && wait_until(&handle->condition, &handle->mutex, deadline)) {
        }
    }
    const Work_Status status = handle->status;
    unlock(&handle->mutex);
    return status;
}

Work_Status get_work_status(Work_Handle *handle) noexcept {
    NOSTD_ASSERT(handle != nullptr);
    if (!handle->mutex.initialized) return Work_Status::EMPTY;

    lock(&handle->mutex);
    const Work_Status status = handle->status;
    unlock(&handle->mutex);
    return status;
}

} // namespace nostd
