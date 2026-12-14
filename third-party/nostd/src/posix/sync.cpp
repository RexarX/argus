#include <nostd/sync.hpp>

#include <nostd/assert.hpp>
#include <nostd/panic.hpp>
#include <nostd/platform.hpp>
#include <nostd/time.hpp>
#include <nostd/types.hpp>

#include <errno.h>
#include <pthread.h>
#include <time.h>
#if NOSTD_OS_LINUX
#include <semaphore.h>
#else
#include <mach/mach.h>
#include <mach/semaphore.h>
#include <mach/sync_policy.h>
#endif

namespace nostd {

void init(Mutex *mutex) noexcept {
    NOSTD_ASSERT(mutex != nullptr && !mutex->initialized);
    if (::pthread_mutex_init(&mutex->native, nullptr) != 0) [[unlikely]] {
        NOSTD_PANIC("Failed to initialize mutex!");
    }
    mutex->initialized = true;
}

void destroy(Mutex *mutex) noexcept {
    if (::pthread_mutex_destroy(get_native_handle(mutex)) != 0) [[unlikely]] {
        NOSTD_PANIC("Failed to destroy mutex!");
    }
    *mutex = {};
}

void lock(Mutex *mutex) noexcept {
    if (::pthread_mutex_lock(get_native_handle(mutex)) != 0) [[unlikely]] {
        NOSTD_PANIC("Failed to lock mutex!");
    }
}

bool try_lock(Mutex *mutex) noexcept {
    const int status = ::pthread_mutex_trylock(get_native_handle(mutex));
    if (status == 0)     return true;
    if (status == EBUSY) return false;
    NOSTD_PANIC("Failed to lock mutex!");
    return false;
}

void unlock(Mutex *mutex) noexcept {
    if (::pthread_mutex_unlock(get_native_handle(mutex)) != 0) [[unlikely]] {
        NOSTD_PANIC("Failed to unlock mutex!");
    }
}

Native_Mutex *get_native_handle(Mutex *mutex) noexcept {
    NOSTD_ASSERT(mutex != nullptr && mutex->initialized);
    return &mutex->native;
}

void init(Read_Write_Mutex *mutex) noexcept {
    NOSTD_ASSERT(mutex != nullptr && !mutex->initialized);
    if (::pthread_rwlock_init(&mutex->native, nullptr) != 0) [[unlikely]] {
        NOSTD_PANIC("Failed to initialize read-write mutex!");
    }
    mutex->initialized = true;
}

void destroy(Read_Write_Mutex *mutex) noexcept {
    if (::pthread_rwlock_destroy(get_native_handle(mutex)) != 0) [[unlikely]] {
        NOSTD_PANIC("Failed to destroy read-write mutex!");
    }
    *mutex = {};
}

void lock_read(Read_Write_Mutex *mutex) noexcept {
    if (::pthread_rwlock_rdlock(get_native_handle(mutex)) != 0) [[unlikely]] {
        NOSTD_PANIC("Failed to lock mutex for reading!");
    }
}

bool try_lock_read(Read_Write_Mutex *mutex) noexcept {
    const int status = ::pthread_rwlock_tryrdlock(get_native_handle(mutex));
    if (status == 0)                         return true;
    if (status == EBUSY || status == EAGAIN) return false;
    NOSTD_PANIC("Failed to lock mutex for reading!");
    return false;
}

void unlock_read(Read_Write_Mutex *mutex) noexcept {
    if (::pthread_rwlock_unlock(get_native_handle(mutex)) != 0) [[unlikely]] {
        NOSTD_PANIC("Failed to unlock mutex for reading!");
    }
}

void lock_write(Read_Write_Mutex *mutex) noexcept {
    if (::pthread_rwlock_wrlock(get_native_handle(mutex)) != 0) [[unlikely]] {
        NOSTD_PANIC("Failed to lock mutex for writing!");
    }
}

bool try_lock_write(Read_Write_Mutex *mutex) noexcept {
    const int status = ::pthread_rwlock_trywrlock(get_native_handle(mutex));
    if (status == 0)     return true;
    if (status == EBUSY) return false;
    NOSTD_PANIC("Failed to lock mutex for writing!");
    return false;
}

void unlock_write(Read_Write_Mutex *mutex) noexcept {
    if (::pthread_rwlock_unlock(get_native_handle(mutex)) != 0) [[unlikely]] {
        NOSTD_PANIC("Failed to unlock mutex for writing!");
    }
}

Native_Read_Write_Mutex *get_native_handle(Read_Write_Mutex *mutex) noexcept {
    NOSTD_ASSERT(mutex != nullptr && mutex->initialized);
    return &mutex->native;
}

void init(Condition_Variable *condition) noexcept {
    NOSTD_ASSERT(condition != nullptr && !condition->initialized);
#if NOSTD_OS_LINUX
    pthread_condattr_t attributes = {};
    if (::pthread_condattr_init(&attributes) != 0) [[unlikely]] {
        NOSTD_PANIC("Failed to initialize condition variable attributes!");
        return;
    }

    int status = ::pthread_condattr_setclock(&attributes, CLOCK_MONOTONIC);
    if (status == 0) status = ::pthread_cond_init(&condition->native, &attributes);
    ::pthread_condattr_destroy(&attributes);
#else
    const int status = ::pthread_cond_init(&condition->native, nullptr);
#endif
    if (status != 0) [[unlikely]] {
        NOSTD_PANIC("Failed to initialize condition variable!");
        return;
    }
    condition->initialized = true;
}

void destroy(Condition_Variable *condition) noexcept {
    if (::pthread_cond_destroy(get_native_handle(condition)) != 0) [[unlikely]] {
        NOSTD_PANIC("Failed to destroy condition variable!");
    }
    *condition = {};
}

void wait(Condition_Variable *condition, Mutex *mutex) noexcept {
    if (::pthread_cond_wait(get_native_handle(condition), get_native_handle(mutex)) != 0) [[unlikely]] {
        NOSTD_PANIC("Failed to wait on condition variable!");
    }
}

bool wait_until(Condition_Variable *condition, Mutex *mutex, Monotonic_Time deadline) noexcept {
    auto *native_condition = get_native_handle(condition);
    auto *native_mutex     = get_native_handle(mutex);
    const Monotonic_Time now = now_monotonic();
    if (deadline <= now) return false;
#if NOSTD_OS_LINUX
    const s64 nanoseconds = deadline.nanoseconds;
#else
    const s64 nanoseconds = (deadline - now).nanoseconds;
#endif
    const timespec timeout = {
        .tv_sec  = static_cast<time_t>(nanoseconds / NANOSECONDS_PER_SECOND),
        .tv_nsec = static_cast<long>(nanoseconds % NANOSECONDS_PER_SECOND),
    };
#if NOSTD_OS_LINUX
    const int status = ::pthread_cond_timedwait(native_condition, native_mutex, &timeout);
#else
    const int status = ::pthread_cond_timedwait_relative_np(native_condition, native_mutex, &timeout);
#endif
    if (status == 0) return true;
    if (status != ETIMEDOUT) [[unlikely]] {
        NOSTD_PANIC("Failed to wait on condition variable!");
    }
    return false;
}

void wake_one(Condition_Variable *condition) noexcept {
    if (::pthread_cond_signal(get_native_handle(condition)) != 0) [[unlikely]] {
        NOSTD_PANIC("Failed to wake condition variable!");
    }
}

void wake_all(Condition_Variable *condition) noexcept {
    if (::pthread_cond_broadcast(get_native_handle(condition)) != 0) [[unlikely]] {
        NOSTD_PANIC("Failed to wake condition variable!");
    }
}

Native_Condition_Variable *get_native_handle(Condition_Variable *condition) noexcept {
    NOSTD_ASSERT(condition != nullptr && condition->initialized);
    return &condition->native;
}

void init(Semaphore *semaphore, s32 initial_count) noexcept {
    NOSTD_ASSERT(semaphore != nullptr && !semaphore->initialized);
    NOSTD_ASSERT(initial_count >= 0);

#if NOSTD_OS_LINUX
    const int status = ::sem_init(&semaphore->native, 0, static_cast<unsigned>(initial_count));
    if (status != 0) [[unlikely]] {
        NOSTD_PANIC("Failed to initialize semaphore!");
    }
#else
    const auto status = ::semaphore_create(mach_task_self(), &semaphore->native, SYNC_POLICY_FIFO, initial_count);
    if (status != KERN_SUCCESS) [[unlikely]] {
        NOSTD_PANIC("Failed to initialize semaphore!");
    }
#endif
    semaphore->initialized = true;
}

void destroy(Semaphore *semaphore) noexcept {
    const auto native = get_native_handle(semaphore);
#if NOSTD_OS_LINUX
    if (::sem_destroy(native) != 0) [[unlikely]] {
        NOSTD_PANIC("Failed to destroy semaphore!");
    }
#else
    if (::semaphore_destroy(mach_task_self(), native) != KERN_SUCCESS) [[unlikely]] {
        NOSTD_PANIC("Failed to destroy semaphore!");
    }
#endif
    *semaphore = {};
}

void signal(Semaphore *semaphore) noexcept {
    const auto native = get_native_handle(semaphore);
#if NOSTD_OS_LINUX
    if (::sem_post(native) != 0) [[unlikely]] {
        NOSTD_PANIC("Failed to signal semaphore!");
    }
#else
    if (::semaphore_signal(native) != KERN_SUCCESS) [[unlikely]] {
        NOSTD_PANIC("Failed to signal semaphore!");
    }
#endif
}

void wait(Semaphore *semaphore) noexcept {
    const auto native = get_native_handle(semaphore);
#if NOSTD_OS_LINUX
    while (::sem_wait(native) != 0) {
        if (errno != EINTR) [[unlikely]] {
            NOSTD_PANIC("Failed to wait on semaphore!");
        }
    }
#else
    kern_return_t status = KERN_ABORTED;
    while (status == KERN_ABORTED) {
        status = ::semaphore_wait(native);
    }
    if (status != KERN_SUCCESS) [[unlikely]] {
        NOSTD_PANIC("Failed to wait on semaphore!");
    }
#endif
}

bool try_wait(Semaphore *semaphore) noexcept {
    const auto native = get_native_handle(semaphore);
#if NOSTD_OS_LINUX
    while (::sem_trywait(native) != 0) {
        if (errno == EAGAIN) return false;
        if (errno != EINTR) [[unlikely]] {
            NOSTD_PANIC("Failed to wait on semaphore!");
        }
    }
    return true;
#else
    kern_return_t status = KERN_ABORTED;
    while (status == KERN_ABORTED) {
        status = ::semaphore_timedwait(native, {});
    }
    if (status == KERN_SUCCESS)             return true;
    if (status == KERN_OPERATION_TIMED_OUT) return false;
    NOSTD_PANIC("Failed to wait on semaphore!");
    return false;
#endif
}

Native_Semaphore_Handle get_native_handle(Semaphore *semaphore) noexcept {
    NOSTD_ASSERT(semaphore != nullptr && semaphore->initialized);
#if NOSTD_OS_LINUX
    return &semaphore->native;
#else
    return semaphore->native;
#endif
}

void init(Barrier *barrier, u32 participant_count) noexcept {
    NOSTD_ASSERT(barrier != nullptr && !barrier->initialized);
    NOSTD_ASSERT(participant_count > 0 && participant_count < static_cast<u32>(S32_MAX));

#if NOSTD_OS_LINUX
    if (::pthread_barrier_init(&barrier->native, nullptr, participant_count) != 0) [[unlikely]] {
        NOSTD_PANIC("Failed to initialize barrier!");
    }
#else
    init(&barrier->mutex);
    init(&barrier->condition);
    barrier->participant_count = participant_count;
#endif
    barrier->initialized = true;
}

void destroy(Barrier *barrier) noexcept {
#if NOSTD_OS_LINUX
    if (::pthread_barrier_destroy(get_native_handle(barrier)) != 0) [[unlikely]] {
        NOSTD_PANIC("Failed to destroy barrier!");
    }
#else
    NOSTD_ASSERT(barrier != nullptr && barrier->initialized);
    destroy(&barrier->condition);
    destroy(&barrier->mutex);
#endif
    *barrier = {};
}

bool wait(Barrier *barrier) noexcept {
#if NOSTD_OS_LINUX
    const int status = ::pthread_barrier_wait(get_native_handle(barrier));
    if (status == PTHREAD_BARRIER_SERIAL_THREAD) return true;
    if (status != 0) [[unlikely]] {
        NOSTD_PANIC("Failed to wait on barrier!");
    }
    return false;
#else
    NOSTD_ASSERT(barrier != nullptr && barrier->initialized);
    lock(&barrier->mutex);
    const u64 generation = barrier->generation;
    barrier->arrived += 1;
    const bool last = barrier->arrived == barrier->participant_count;
    if (last) {
        barrier->arrived = 0;
        barrier->generation += 1;
        wake_all(&barrier->condition);
    } else {
        while (generation == barrier->generation) {
            wait(&barrier->condition, &barrier->mutex);
        }
    }
    unlock(&barrier->mutex);
    return last;
#endif
}

#if NOSTD_OS_LINUX
Native_Barrier *get_native_handle(Barrier *barrier) noexcept {
    NOSTD_ASSERT(barrier != nullptr && barrier->initialized);
    return &barrier->native;
}
#endif

} // namespace nostd
