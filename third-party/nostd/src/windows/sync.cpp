#include <nostd/sync.hpp>

#include <nostd/assert.hpp>
#include <nostd/panic.hpp>
#include <nostd/time.hpp>
#include <nostd/types.hpp>

#include "../windows_api.hpp"

namespace nostd {

void init(Mutex *mutex) noexcept {
    NOSTD_ASSERT(mutex != nullptr && !mutex->initialized);
    ::InitializeSRWLock(reinterpret_cast<Native_Mutex *>(&mutex->native));
    mutex->initialized = true;
}

void destroy(Mutex *mutex) noexcept {
    (void)get_native_handle(mutex);
    *mutex = {};
}

void lock(Mutex *mutex) noexcept {
    ::AcquireSRWLockExclusive(get_native_handle(mutex));
}

bool try_lock(Mutex *mutex) noexcept {
    return ::TryAcquireSRWLockExclusive(get_native_handle(mutex)) != 0;
}

void unlock(Mutex *mutex) noexcept {
    ::ReleaseSRWLockExclusive(get_native_handle(mutex));
}

Native_Mutex *get_native_handle(Mutex *mutex) noexcept {
    NOSTD_ASSERT(mutex != nullptr && mutex->initialized);
    return reinterpret_cast<Native_Mutex *>(&mutex->native);
}

void init(Read_Write_Mutex *mutex) noexcept {
    NOSTD_ASSERT(mutex != nullptr && !mutex->initialized);
    ::InitializeSRWLock(reinterpret_cast<Native_Read_Write_Mutex *>(&mutex->native));
    mutex->initialized = true;
}

void destroy(Read_Write_Mutex *mutex) noexcept {
    (void)get_native_handle(mutex);
    *mutex = {};
}

void lock_read(Read_Write_Mutex *mutex) noexcept {
    ::AcquireSRWLockShared(get_native_handle(mutex));
}

bool try_lock_read(Read_Write_Mutex *mutex) noexcept {
    return ::TryAcquireSRWLockShared(get_native_handle(mutex)) != 0;
}

void unlock_read(Read_Write_Mutex *mutex) noexcept {
    ::ReleaseSRWLockShared(get_native_handle(mutex));
}

void lock_write(Read_Write_Mutex *mutex) noexcept {
    ::AcquireSRWLockExclusive(get_native_handle(mutex));
}

bool try_lock_write(Read_Write_Mutex *mutex) noexcept {
    return ::TryAcquireSRWLockExclusive(get_native_handle(mutex)) != 0;
}

void unlock_write(Read_Write_Mutex *mutex) noexcept {
    ::ReleaseSRWLockExclusive(get_native_handle(mutex));
}

Native_Read_Write_Mutex *get_native_handle(Read_Write_Mutex *mutex) noexcept {
    NOSTD_ASSERT(mutex != nullptr && mutex->initialized);
    return reinterpret_cast<Native_Read_Write_Mutex *>(&mutex->native);
}

void init(Condition_Variable *condition) noexcept {
    NOSTD_ASSERT(condition != nullptr && !condition->initialized);
    ::InitializeConditionVariable(reinterpret_cast<Native_Condition_Variable *>(&condition->native));
    condition->initialized = true;
}

void destroy(Condition_Variable *condition) noexcept {
    (void)get_native_handle(condition);
    *condition = {};
}

void wait(Condition_Variable *condition, Mutex *mutex) noexcept {
    if (!::SleepConditionVariableSRW(
            get_native_handle(condition), get_native_handle(mutex), windows::WAIT_FOREVER, 0)) [[unlikely]] {
        NOSTD_PANIC("Failed to wait on condition variable!");
    }
}

bool wait_until(Condition_Variable *condition, Mutex *mutex, Monotonic_Time deadline) noexcept {
    auto *native_condition = get_native_handle(condition);
    auto *native_mutex     = get_native_handle(mutex);
    constexpr windows::Dword CONDITION_TIMEOUT = 1460;
    constexpr s64 MAX_WAIT = windows::WAIT_FOREVER - 1;
    while (true) {
        const Monotonic_Time now = now_monotonic();
        if (deadline <= now) return false;
        const s64 remaining = (deadline - now).nanoseconds;
        const s64 millis = 1 + (remaining - 1) / NANOSECONDS_PER_MILLISECOND;
        const auto timeout = static_cast<windows::Dword>(millis > MAX_WAIT ? MAX_WAIT : millis);
        if (::SleepConditionVariableSRW(native_condition, native_mutex, timeout, 0)) return true;
        if (::GetLastError() != CONDITION_TIMEOUT) [[unlikely]] {
            NOSTD_PANIC("Failed to wait on condition variable!");
            return false;
        }
    }
}

void wake_one(Condition_Variable *condition) noexcept {
    ::WakeConditionVariable(get_native_handle(condition));
}

void wake_all(Condition_Variable *condition) noexcept {
    ::WakeAllConditionVariable(get_native_handle(condition));
}

Native_Condition_Variable *get_native_handle(Condition_Variable *condition) noexcept {
    NOSTD_ASSERT(condition != nullptr && condition->initialized);
    return reinterpret_cast<Native_Condition_Variable *>(&condition->native);
}

void init(Semaphore *semaphore, s32 initial_count) noexcept {
    NOSTD_ASSERT(semaphore != nullptr && !semaphore->initialized);
    NOSTD_ASSERT(initial_count >= 0);

    semaphore->native = ::CreateSemaphoreW(nullptr, initial_count, S32_MAX, nullptr);
    if (semaphore->native == nullptr) [[unlikely]] {
        NOSTD_PANIC("Failed to initialize semaphore!");
    }
    semaphore->initialized = true;
}

void destroy(Semaphore *semaphore) noexcept {
    if (!::CloseHandle(get_native_handle(semaphore))) [[unlikely]] {
        NOSTD_PANIC("Failed to destroy semaphore!");
    }
    *semaphore = {};
}

void signal(Semaphore *semaphore) noexcept {
    if (!::ReleaseSemaphore(get_native_handle(semaphore), 1, nullptr)) [[unlikely]] {
        NOSTD_PANIC("Failed to signal semaphore!");
    }
}

void wait(Semaphore *semaphore) noexcept {
    if (::WaitForSingleObject(get_native_handle(semaphore), windows::WAIT_FOREVER) != windows::WAIT_SIGNALED) [[unlikely]] {
        NOSTD_PANIC("Failed to wait on semaphore!");
    }
}

bool try_wait(Semaphore *semaphore) noexcept {
    const windows::Dword status = ::WaitForSingleObject(get_native_handle(semaphore), 0);
    if (status == windows::WAIT_SIGNALED)  return true;
    if (status == windows::WAIT_TIMED_OUT) return false;
    NOSTD_PANIC("Failed to wait on semaphore!");
    return false;
}

Native_Semaphore_Handle get_native_handle(Semaphore *semaphore) noexcept {
    NOSTD_ASSERT(semaphore != nullptr && semaphore->initialized);
    return semaphore->native;
}

void init(Barrier *barrier, u32 participant_count) noexcept {
    NOSTD_ASSERT(barrier != nullptr && !barrier->initialized);
    NOSTD_ASSERT(participant_count > 0 && participant_count < static_cast<u32>(S32_MAX));
    auto *native = reinterpret_cast<Native_Barrier *>(&barrier->native);
    if (!::InitializeSynchronizationBarrier(native, static_cast<long>(participant_count), -1)) [[unlikely]] {
        NOSTD_PANIC("Failed to initialize barrier!");
    }

    barrier->initialized = true;
}

void destroy(Barrier *barrier) noexcept {
    if (!::DeleteSynchronizationBarrier(get_native_handle(barrier))) [[unlikely]] {
        NOSTD_PANIC("Failed to destroy barrier!");
    }
    *barrier = {};
}

bool wait(Barrier *barrier) noexcept {
    return ::EnterSynchronizationBarrier(get_native_handle(barrier), 0) != 0;
}

Native_Barrier *get_native_handle(Barrier *barrier) noexcept {
    NOSTD_ASSERT(barrier != nullptr && barrier->initialized);
    return reinterpret_cast<Native_Barrier *>(&barrier->native);
}

} // namespace nostd
