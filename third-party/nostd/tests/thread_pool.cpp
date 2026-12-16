#include <nostd/thread_pool.hpp>

#include <nostd/atomic.hpp>
#include <nostd/sync.hpp>
#include <nostd/thread.hpp>
#include <nostd/time.hpp>
#include <nostd/types.hpp>

#include "check.hpp"

#include <stdlib.h>

using namespace nostd;

namespace {

struct Work_Test {
    Work work;
    u32 hits = 0;
};

void count_work(void *data) noexcept {
    auto *test = static_cast<Work_Test *>(data);
    atomic_add(&test->hits, 1u, Memory_Order::RELAXED);
}

constexpr usize BURST_SIZE = 288;

struct Submit_Burst {
    Thread_Pool *pool = nullptr;
    Work_Test *items  = nullptr;
    bool accepted     = false;
};

void submit_burst(void *data) noexcept {
    auto *burst   = static_cast<Submit_Burst *>(data);
    bool accepted = true;
    for (usize index = 0; index < BURST_SIZE; index += 1) {
        accepted = submit_untracked(burst->pool, burst->items[index].work) && accepted;
    }
    burst->accepted = accepted;
}

constexpr usize ORDER_BATCH_SIZE = 32;

struct Work_Order {
    Thread_Pool *pool             = nullptr;
    Work items[ORDER_BATCH_SIZE]  = {};
    usize order[ORDER_BATCH_SIZE] = {};
    usize count                   = 0;
};

struct Ordered_Work {
    Work_Order *order = nullptr;
    usize index       = 0;
};

void record_work_order(void *data) noexcept {
    auto *work   = static_cast<Ordered_Work *>(data);
    auto *order = work->order;
    if (order->count == ORDER_BATCH_SIZE) ::abort();
    order->order[order->count] = work->index;
    order->count += 1;
}

void submit_ordered_items(void *data) noexcept {
    auto *order = static_cast<Work_Order *>(data);
    for (const auto &work : order->items) {
        if (!submit_untracked(order->pool, work)) ::abort();
    }
}

void test_local_work_order() {
    Thread_Pool pool;
    if (!init(&pool, 1)) ::abort();
    Work_Order order = {.pool = &pool};
    Ordered_Work items[ORDER_BATCH_SIZE] = {};
    for (usize index = 0; index < ORDER_BATCH_SIZE; index += 1) {
        items[index]       = {.order = &order, .index = index};
        order.items[index] = {.proc = record_work_order, .data = &items[index]};
    }
    const Work root = {.proc = submit_ordered_items, .data = &order};
    for (usize round = 0; round < 12; round += 1) {
        order.count = 0;
        if (!submit_untracked(&pool, root)) ::abort();
        wait_for_idle(&pool);
        CHECK(order.count == ORDER_BATCH_SIZE);
        for (usize index = 0; index < ORDER_BATCH_SIZE; index += 1) {
            CHECK(order.order[index] == ORDER_BATCH_SIZE - 1 - index);
        }
    }
    destroy(&pool);
}

struct Steal_Test {
    Thread_Pool *pool = nullptr;
    Work child;
    Semaphore done;
    Thread_Id owner   = 0;
    Thread_Id thief   = 0;
    bool accepted     = false;
};

struct Blocking_Work {
    Semaphore entered;
    Semaphore release;
    bool completed = false;
};

void run_blocking_work(void *data) noexcept {
    auto *work = static_cast<Blocking_Work *>(data);
    signal(&work->entered);
    wait(&work->release);
    work->completed = true;
}

struct Work_Waiter {
    const Thread_Pool *pool = nullptr;
    Work_Handle handle;
    Semaphore *ready         = nullptr;
    Work_Status observed     = Work_Status::EMPTY;
};

void wait_for_work(void *data) noexcept {
    auto *waiter = static_cast<Work_Waiter *>(data);
    signal(waiter->ready);
    waiter->observed = wait(*waiter->pool, waiter->handle);
}

void test_work_handles() {
    Thread_Pool pool;
    if (!init(&pool, 1)) ::abort();
    CHECK(get_worker_count(pool) == 1);
    CHECK(get_status(pool) == Thread_Pool_Status::IDLE);
    CHECK(is_idle(pool));
    CHECK(get_work_status(pool, {}) == Work_Status::EMPTY);

    Blocking_Work blocker;
    init(&blocker.entered);
    init(&blocker.release);
    const Work_Handle running = submit(&pool, {.proc = run_blocking_work, .data = &blocker});
    if (!is_valid(pool, running)) ::abort();
    wait(&blocker.entered);
    CHECK(get_work_status(pool, running) == Work_Status::RUNNING);
    CHECK(!cancel(pool, running));

    Work_Test work;
    const Work_Handle pending = submit(&pool, {.proc = count_work, .data = &work});
    if (!is_valid(pool, pending)) ::abort();
    CHECK(get_work_status(pool, pending) == Work_Status::QUEUED);
    CHECK(get_pending_work_count(pool) == 2);
    CHECK(get_status(pool) == Thread_Pool_Status::RUNNING);
    CHECK(!is_idle(pool));
    const Monotonic_Time deadline = now_monotonic() + milliseconds(5);
    CHECK(wait_until(pool, pending, deadline) == Work_Status::QUEUED);
    CHECK(now_monotonic() >= deadline);
    CHECK(wait_for(pool, pending, milliseconds(0)) == Work_Status::QUEUED);
    CHECK(cancel(pool, pending));
    CHECK(get_work_status(pool, pending) == Work_Status::CANCEL_REQUESTED);
    CHECK(!cancel(pool, pending));

    Work_Test copied;
    const Work descriptor{.proc = count_work, .data = &copied};
    const Work_Handle first  = submit(&pool, descriptor);
    const Work_Handle second = submit(&pool, descriptor);
    CHECK(is_valid(pool, first));
    CHECK(is_valid(pool, second));
    CHECK(cancel(pool, first));
    CHECK(get_work_status(pool, second) == Work_Status::QUEUED);

    Semaphore ready;
    init(&ready);
    Thread threads[2] = {};
    Work_Waiter waiters[2] = {
        {.pool = &pool, .handle = running, .ready = &ready},
        {.pool = &pool, .handle = running, .ready = &ready}
    };
    for (usize index = 0; index < 2; index += 1) {
        if (!init(&threads[index], wait_for_work, &waiters[index])) ::abort();
    }
    wait(&ready);
    wait(&ready);
    signal(&blocker.release);
    CHECK(wait(pool, pending) == Work_Status::CANCELED);
    CHECK(wait(pool, first) == Work_Status::CANCELED);
    CHECK(wait(pool, second) == Work_Status::COMPLETED);
    CHECK(work.hits == 0);
    CHECK(copied.hits == 1);
    for (usize index = 0; index < 2; index += 1) {
        join(&threads[index]);
        CHECK(waiters[index].observed == Work_Status::COMPLETED);
    }
    CHECK(blocker.completed);
    destroy(&pool);
    CHECK(get_work_status(pool, running) == Work_Status::EMPTY);

    // Reinitializing the pool also leaves its old handles invalid.
    blocker.completed = false;
    const Work unrelated = {.proc = run_blocking_work, .data = &blocker};
    if (!init(&pool, 2) || !submit_untracked(&pool, unrelated)) ::abort();
    CHECK(!is_valid(pool, pending));
    CHECK(wait(pool, pending) == Work_Status::EMPTY);
    wait(&blocker.entered);
    const Work_Handle next = submit(&pool, {.proc = count_work, .data = &work});
    CHECK(wait_for(pool, next, seconds(2)) == Work_Status::COMPLETED);
    CHECK(work.hits == 1);
    CHECK(!blocker.completed);
    signal(&blocker.release);
    destroy(&pool);
    destroy(&ready);
    destroy(&blocker.release);
    destroy(&blocker.entered);
}

struct Stop_Test {
    Thread_Pool *pool         = nullptr;
    Work local;
    Semaphore entered;
    bool queued_canceled      = false;
    bool rejected_work        = false;
    Thread_Pool_Status status = Thread_Pool_Status::IDLE;
};

void run_until_stopped(void *data) noexcept {
    auto *test = static_cast<Stop_Test *>(data);
    const Work_Handle queued = submit(test->pool, test->local);
    if (!is_valid(*test->pool, queued)) ::abort();
    signal(&test->entered);
    const Monotonic_Time deadline = now_monotonic() + seconds(2);
    while (now_monotonic() < deadline) {
        if (get_work_status(*test->pool, queued) == Work_Status::CANCELED) {
            test->queued_canceled = true;
            break;
        }
        yield_thread();
    }
    test->status = get_status(*test->pool);
    const Work_Handle rejected = submit(test->pool, Work{.proc = [](void *) noexcept {}});
    test->rejected_work = !is_valid(*test->pool, rejected);
}

void test_stop() {
    Thread_Pool pool;
    CHECK(get_status(pool) == Thread_Pool_Status::IDLE);
    if (!init(&pool, 1)) ::abort();
    Work_Test local;
    Work_Test external;
    Stop_Test test{.pool = &pool, .local = {.proc = count_work, .data = &local}, .entered = {}};
    init(&test.entered);
    const Work_Handle running = submit(&pool, {.proc = run_until_stopped, .data = &test});
    if (!is_valid(pool, running)) ::abort();
    wait(&test.entered);
    const Work outside{.proc = count_work, .data = &external};
    if (!submit_untracked(&pool, outside)) ::abort();
    stop(&pool);
    CHECK(test.queued_canceled);
    CHECK(test.status == Thread_Pool_Status::STOPPING);
    CHECK(test.rejected_work);
    CHECK(wait(pool, running) == Work_Status::EMPTY);
    CHECK(local.hits == 0);
    CHECK(external.hits == 0);
    CHECK(get_worker_count(pool) == 0);
    CHECK(get_status(pool) == Thread_Pool_Status::IDLE);
    CHECK(is_idle(pool));
    destroy(&test.entered);
}

void run_stolen_work(void *data) noexcept {
    auto *test  = static_cast<Steal_Test *>(data);
    test->thief = get_thread_id();
    signal(&test->done);
}

void submit_work_to_steal(void *data) noexcept {
    auto *test     = static_cast<Steal_Test *>(data);
    test->owner    = get_thread_id();
    test->accepted = submit_untracked(test->pool, test->child);
    if (test->accepted) wait(&test->done);
}

} // namespace

void test_thread_pool() {
    test_stop();
    test_local_work_order();
    test_work_handles();
    Thread_Pool pool;

    Work_Test items[4][BURST_SIZE] = {};
    Submit_Burst bursts[4] = {};
    Work roots[2] = {};
    Thread producers[2] = {};
    for (usize burst = 0; burst < 4; burst += 1) {
        bursts[burst] = {.pool = &pool, .items = items[burst]};
        for (auto &work : items[burst]) {
            work.work = {.proc = count_work, .data = &work};
        }
    }
    for (usize root = 0; root < 2; root += 1) {
        roots[root] = {.proc = submit_burst, .data = &bursts[root]};
    }

    // One worker forces the local ring to overflow before it can drain.
    if (!init(&pool, 1)) ::abort();
    CHECK(submit_untracked(&pool, roots[0]));
    destroy(&pool);
    CHECK(bursts[0].accepted);
    CHECK(pool._state == nullptr);
    for (const auto &work : items[0]) {
        CHECK(work.hits == 1);
    }

    if (!init(&pool, 4)) ::abort();
    Steal_Test steal_test = {
        .pool  = &pool,
        .child = {.proc = run_stolen_work, .data = &steal_test},
    };
    const Work to_steal = {.proc = submit_work_to_steal, .data = &steal_test};
    init(&steal_test.done);
    CHECK(submit_untracked(&pool, to_steal));
    wait_for_idle(&pool);
    CHECK(steal_test.accepted);
    CHECK(steal_test.thief != 0 && steal_test.thief != steal_test.owner);
    destroy(&steal_test.done);

    for (auto &work : items[0]) {
        work.hits = 0;
    }
    for (usize index = 0; index < 2; index += 1) {
        CHECK(submit_untracked(&pool, roots[index]));
        if (!init(&producers[index], submit_burst, &bursts[2 + index])) ::abort();
    }
    for (auto &producer : producers) {
        join(&producer);
    }
    wait_for_idle(&pool);
    CHECK(get_status(pool) == Thread_Pool_Status::IDLE);
    for (const auto &burst : bursts) {
        CHECK(burst.accepted);
    }
    for (const auto &burst : items) {
        for (const auto &work : burst) {
            CHECK(work.hits == 1);
        }
    }
    destroy(&pool);
}
