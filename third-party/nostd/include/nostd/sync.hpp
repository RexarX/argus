#pragma once

#include <nostd/native.hpp>
#include <nostd/platform.hpp>
#include <nostd/time.hpp>
#include <nostd/types.hpp>

namespace nostd {

// Initialize before use. Keep live objects at stable addresses and destroy them
// after all users finish. Locks are nonrecursive and have no upgrade operation.
// Native handles are borrowed. Ownership and destruction stay with these types.
using Native_Mutex              = native::Mutex;
using Native_Read_Write_Mutex   = native::Read_Write_Mutex;
using Native_Condition_Variable = native::Condition_Variable;
using Native_Semaphore_Handle   = native::Semaphore_Handle;
#if !NOSTD_OS_MACOS
using Native_Barrier            = native::Barrier;
#endif

struct Mutex {
    native::Mutex_Storage native;
    bool initialized = false;
};

NOSTD_API void init(Mutex *mutex) noexcept;
NOSTD_API void destroy(Mutex *mutex) noexcept;

NOSTD_API void lock(Mutex *mutex) noexcept;
[[nodiscard]] NOSTD_API bool try_lock(Mutex *mutex) noexcept;
NOSTD_API void unlock(Mutex *mutex) noexcept;

[[nodiscard]] NOSTD_API Native_Mutex *get_native_handle(Mutex *mutex) noexcept;

struct Read_Write_Mutex {
    native::Read_Write_Mutex_Storage native;
    bool initialized = false;
};

NOSTD_API void init(Read_Write_Mutex *mutex) noexcept;
NOSTD_API void destroy(Read_Write_Mutex *mutex) noexcept;

NOSTD_API void lock_read(Read_Write_Mutex *mutex) noexcept;
[[nodiscard]] NOSTD_API bool try_lock_read(Read_Write_Mutex *mutex) noexcept;
NOSTD_API void unlock_read(Read_Write_Mutex *mutex) noexcept;
NOSTD_API void lock_write(Read_Write_Mutex *mutex) noexcept;
[[nodiscard]] NOSTD_API bool try_lock_write(Read_Write_Mutex *mutex) noexcept;
NOSTD_API void unlock_write(Read_Write_Mutex *mutex) noexcept;

[[nodiscard]] NOSTD_API Native_Read_Write_Mutex *get_native_handle(Read_Write_Mutex *mutex) noexcept;

struct Condition_Variable {
    native::Condition_Variable_Storage native = {};
    bool initialized                          = false;
};

NOSTD_API void init(Condition_Variable *condition) noexcept;
NOSTD_API void destroy(Condition_Variable *condition) noexcept;

// Releases and reacquires the held mutex. Always recheck the predicate after waking.
NOSTD_API void wait(Condition_Variable *condition, Mutex *mutex) noexcept;

// Returns false on timeout. A wake still requires rechecking the predicate.
[[nodiscard]] NOSTD_API bool wait_until(
        Condition_Variable *condition,
        Mutex *mutex,
        Monotonic_Time deadline) noexcept;
NOSTD_API void wake_one(Condition_Variable *condition) noexcept;
NOSTD_API void wake_all(Condition_Variable *condition) noexcept;

[[nodiscard]] NOSTD_API Native_Condition_Variable *get_native_handle(Condition_Variable *condition) noexcept;

struct Semaphore {
    native::Semaphore_Storage native = {};
    bool initialized                 = false;
};

// Keep the number of unconsumed permits within [0, S32_MAX].
NOSTD_API void init(Semaphore *semaphore, s32 initial_count = 0) noexcept;
NOSTD_API void destroy(Semaphore *semaphore) noexcept;

NOSTD_API void signal(Semaphore *semaphore) noexcept;
NOSTD_API void wait(Semaphore *semaphore) noexcept;
[[nodiscard]] NOSTD_API bool try_wait(Semaphore *semaphore) noexcept;

[[nodiscard]] NOSTD_API Native_Semaphore_Handle get_native_handle(Semaphore *semaphore) noexcept;

struct Barrier {
#if NOSTD_OS_MACOS
    Mutex mutex;
    Condition_Variable condition;
    u32 participant_count = 0;
    u32 arrived           = 0;
    u64 generation        = 0;
#else
    native::Barrier_Storage native;
#endif
    bool initialized      = false;
};

// The participant count must be in [1, S32_MAX).
NOSTD_API void init(Barrier *barrier, u32 participant_count) noexcept;
NOSTD_API void destroy(Barrier *barrier) noexcept;

// True for one participant per round. Each round uses the same participant count.
NOSTD_API bool wait(Barrier *barrier) noexcept;

#if !NOSTD_OS_MACOS
[[nodiscard]] NOSTD_API Native_Barrier *get_native_handle(Barrier *barrier) noexcept;
#endif

} // namespace nostd
