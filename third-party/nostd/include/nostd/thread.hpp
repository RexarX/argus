#pragma once

#include <nostd/native.hpp>
#include <nostd/platform.hpp>
#include <nostd/types.hpp>

namespace nostd {

using Thread_Proc = void (*)(void *) noexcept;
using Thread_Id   = u64;

using Native_Thread_Handle = native::Thread_Handle;

// Keep the object and callback data alive at stable addresses until join.
// Finish init before accessing the handle or joining from another thread.
struct Thread {
    Native_Thread_Handle handle = {};
    Thread_Proc proc            = nullptr;
    void *data                  = nullptr;
    bool initialize_storage     = false;
};

// Starts the callback immediately. By default it receives its own temporary storage.
// With initialization disabled, temporary allocation still initializes storage on demand.
// On OS creation failure the thread stays empty.
[[nodiscard]] NOSTD_API bool init(
        Thread *thread,
        Thread_Proc proc,
        void *data = nullptr,
        bool init_temporary_storage = true) noexcept;

NOSTD_API void join(Thread *thread) noexcept;

[[nodiscard]] inline bool is_joinable(const Thread &thread) noexcept { return thread.proc != nullptr; }

// Borrowed until join. Native callers must leave ownership with Thread.
[[nodiscard]] NOSTD_API Native_Thread_Handle get_native_handle(const Thread &thread) noexcept;


NOSTD_API void yield_thread() noexcept;

// The OS can reuse IDs after a thread exits.
[[nodiscard]] NOSTD_API Thread_Id get_thread_id() noexcept;

// Number of online logical CPU cores reported by the OS.
[[nodiscard]] NOSTD_API u32 get_core_count() noexcept;

} // namespace nostd
