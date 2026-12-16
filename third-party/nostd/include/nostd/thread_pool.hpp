#pragma once

#include <nostd/types.hpp>
#include <nostd/platform.hpp>
#include <nostd/thread.hpp>
#include <nostd/time.hpp>

namespace nostd {

using Work_Proc = void (*)(void *) noexcept;

struct Work {
    Work_Proc proc = nullptr;
    void *data     = nullptr;
};

enum class Work_Status : u8 {
    EMPTY,
    QUEUED,
    RUNNING,
    CANCEL_REQUESTED,
    CANCELED,
    COMPLETED,
};

struct Work_Handle_State;

// Copyable reference to one submission. The pool keeps completion records
// until stop or destroy. Handles expire when their pool shuts down.
struct Work_Handle {
    Work_Handle_State *_state = nullptr;
    u64 _pool_generation      = 0;
};

struct Thread_Pool_State;

struct Thread_Pool {
    Thread_Pool_State *_state = nullptr;
};

enum class Thread_Pool_Status : u8 {
    IDLE,
    RUNNING,
    STOPPING = 3,
};

// Keep the initialized pool at a stable address. The worker count must be in [1, S32_MAX).
// Returns false on initialization failure and leaves the pool empty.
[[nodiscard]] NOSTD_API bool init(Thread_Pool *pool, u32 worker_count = nostd::get_core_count()) noexcept;

// Call outside the pool after quiescing other external pool calls. Already-submitted
// items and their descendants run to completion before the pool is destroyed.
NOSTD_API void destroy(Thread_Pool *pool) noexcept;

// Call outside the pool after quiescing other external pool calls. Discards
// queued work, requests that running callbacks finish, joins, and clears the pool.
NOSTD_API void stop(Thread_Pool *pool) noexcept;

// Submits a copy of the descriptor and returns its handle, or an empty handle
// if the pool cannot accept it. Keep callback data alive through execution or discard.
// Concurrent submissions are supported.
[[nodiscard]] NOSTD_API Work_Handle submit(Thread_Pool *pool, Work work) noexcept;

// Submits work without retaining a completion record.
[[nodiscard]] NOSTD_API bool submit_untracked(Thread_Pool *pool, Work work) noexcept;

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

// External callers must synchronize handle operations with pool shutdown.
[[nodiscard]] NOSTD_API bool is_valid(const Thread_Pool &pool, Work_Handle handle) noexcept;

// Cancels a queued work item if the callback has yet to start. Wait for CANCELED
// before reusing its storage. The worker still has to remove it from the queue.
[[nodiscard]] NOSTD_API bool cancel(const Thread_Pool &pool, Work_Handle handle) noexcept;

// Call outside the owning pool. Terminal handles return immediately. Invalid
// handles return EMPTY.
NOSTD_API Work_Status wait(const Thread_Pool &pool, Work_Handle handle) noexcept;

// Returns the status at timeout or completion. A nonpositive duration polls.
NOSTD_API Work_Status wait_for(const Thread_Pool &pool, Work_Handle handle, Duration duration) noexcept;
NOSTD_API Work_Status wait_until(const Thread_Pool &pool, Work_Handle handle, Monotonic_Time deadline) noexcept;

[[nodiscard]] NOSTD_API Work_Status get_work_status(const Thread_Pool &pool, Work_Handle handle) noexcept;

} // namespace nostd
