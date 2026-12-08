#include <nostd/spin_lock.hpp>

#include <nostd/assert.hpp>
#include <nostd/atomic.hpp>
#include <nostd/panic.hpp>
#include <nostd/platform.hpp>

namespace nostd {

void lock(Spin_Lock *spin) noexcept {
    NOSTD_ASSERT(spin != nullptr);

    while (true) {
        if (!atomic_exchange(&spin->state, true, Memory_Order::ACQUIRE)) return;
        while (atomic_load(&spin->state, Memory_Order::RELAXED)) {
            NOSTD_PAUSE_CPU();
        }
    }
}

bool try_lock(Spin_Lock *spin) noexcept {
    NOSTD_ASSERT(spin != nullptr);
    return !atomic_exchange(&spin->state, true, Memory_Order::ACQUIRE);
}

bool try_lock_until(Spin_Lock *spin, Monotonic_Time deadline) noexcept {
    NOSTD_ASSERT(spin != nullptr);

    while (true) {
        if (try_lock(spin)) return true;
        if (now_monotonic() >= deadline) return false;
        while (atomic_load(&spin->state, Memory_Order::RELAXED)) {
            if (now_monotonic() >= deadline) return false;
            NOSTD_PAUSE_CPU();
        }
    }
}

bool try_lock_for(Spin_Lock *spin, Duration duration) noexcept {
    NOSTD_ASSERT(spin != nullptr);

    if (duration.nanoseconds < 0) {
        NOSTD_ASSERT(false, "Spin lock duration is negative: %!", duration.nanoseconds);
        return try_lock(spin);
    }
    if (duration.nanoseconds == 0) return try_lock(spin);
    return try_lock_until(spin, now_monotonic() + duration);
}

void lock_for(Spin_Lock *spin, Duration duration) noexcept {
    if (!try_lock_for(spin, duration)) [[unlikely]] {
        NOSTD_PANIC("Spin lock timed out!");
    }
}

void lock_until(Spin_Lock *spin, Monotonic_Time deadline) noexcept {
    if (!try_lock_until(spin, deadline)) [[unlikely]] {
        NOSTD_PANIC("Spin lock timed out!");
    }
}

void unlock(Spin_Lock *spin) noexcept {
    NOSTD_ASSERT(spin != nullptr);
    atomic_store(&spin->state, false, Memory_Order::RELEASE);
}

bool try_unlock(Spin_Lock *spin) noexcept {
    NOSTD_ASSERT(spin != nullptr);
    bool expected = true;
    return atomic_compare_exchange(&spin->state, &expected, false, Memory_Order::RELEASE, Memory_Order::RELAXED);
}

} // namespace nostd
