#pragma once

#include <nostd/types.hpp>
#include <nostd/platform.hpp>
#include <nostd/sync.hpp>
#include <nostd/thread.hpp>
#include <nostd/time.hpp>

namespace nostd {

struct Thread_Pool_State;

using Work_Proc = void (*)(void *) noexcept;

struct Work {
    Work_Proc proc = nullptr;
    void *data     = nullptr;
};

struct Thread_Pool {
    Thread_Pool_State *state = nullptr;
};

enum class Thread_Pool_Status : u8 {
    IDLE,
    RUNNING,
    STOPPING,
};

enum class Work_Status : u8 {
    EMPTY,
    READY,
    QUEUED,
    RUNNING,
    CANCEL_REQUESTED,
    CANCELED,
    COMPLETED,
};

// An optional one-shot submission. Keep it at a stable address until terminal.
// The caller owns the callback data. Use the free functions to inspect a live handle.
struct Work_Handle {
    Work work;
    Thread_Pool_State *pool = nullptr;
    Mutex mutex;
    Condition_Variable condition;
    Work_Status status      = Work_Status::EMPTY;
};

// Keep the initialized pool at a stable address. The worker count must be in [1, S32_MAX).
// Returns false on allocation or thread creation failure and leaves the pool empty.
[[nodiscard]] NOSTD_API bool init(Thread_Pool *pool, u32 worker_count = nostd::get_core_count()) noexcept;

// Stop external submissions first. Already-submitted items and their descendants
// run to completion. Only a thread outside this pool may destroy it.
NOSTD_API void destroy(Thread_Pool *pool) noexcept;

// Call outside the pool after quiescing other external pool calls. Discards
// queued work, requests that running callbacks finish, joins, and clears the pool.
// External callers can still wait on individual work handles during stop.
NOSTD_API void stop(Thread_Pool *pool) noexcept;

// Submits a copy of the work descriptor. Keep its callback data alive until
// the callback finishes or the work is discarded. Concurrent submissions are supported.
// Returns false if stopping, the shared queue cannot grow, or the work limit is reached.
[[nodiscard]] NOSTD_API bool submit(Thread_Pool *pool, Work work) noexcept;

// A rejected submission leaves the handle ready for retry.
[[nodiscard]] NOSTD_API bool submit(Thread_Pool *pool, Work_Handle *handle) noexcept;

// Waits until the pool next has no queued or running work. Quiesce external
// producers first to wait for a closed batch. Call from outside this pool.
NOSTD_API void wait_for_idle(Thread_Pool *pool) noexcept;

[[nodiscard]] NOSTD_API bool is_idle(const Thread_Pool &pool) noexcept;

// Running callbacks can poll this during stop. An empty pool reports true.
// Outside callers must synchronize with pool destruction.
[[nodiscard]] NOSTD_API bool is_stop_requested(const Thread_Pool &pool) noexcept;

[[nodiscard]] NOSTD_API u32 get_worker_count(const Thread_Pool &pool) noexcept;

// Includes queued items and callbacks already running.
[[nodiscard]] NOSTD_API u64 get_pending_work_count(const Thread_Pool &pool) noexcept;

// Snapshot of the pool lifecycle and work in flight. A running callback may
// query its own pool during stop. Outside callers must synchronize with shutdown.
[[nodiscard]] NOSTD_API Thread_Pool_Status get_status(const Thread_Pool &pool) noexcept;

NOSTD_API void init(Work_Handle *handle, Work work) noexcept;

// Destroy when ready, completed, or canceled and after all handle users return.
NOSTD_API void destroy(Work_Handle *handle) noexcept;

// Cancels a queued work item if the callback has yet to start. Wait for CANCELED
// before reusing its storage. The worker still has to remove it from the queue.
[[nodiscard]] NOSTD_API bool cancel(Work_Handle *handle) noexcept;

// Call outside the owning pool. Returns immediately for a ready or terminal handle.
NOSTD_API Work_Status wait(Work_Handle *handle) noexcept;

// Returns the status at timeout or completion. A nonpositive duration polls.
NOSTD_API Work_Status wait_for(Work_Handle *handle, Duration duration) noexcept;
NOSTD_API Work_Status wait_until(Work_Handle *handle, Monotonic_Time deadline) noexcept;

[[nodiscard]] NOSTD_API Work_Status get_work_status(Work_Handle *handle) noexcept;

} // namespace nostd
