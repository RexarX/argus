#pragma once

// false is free and true is held. The lock does not record which thread holds it.
// The state is a bool because that is the whole value. Its atomic operations are
// the one-byte operations in atomic.hpp.

#include <nostd/platform.hpp>
#include <nostd/time.hpp>

namespace nostd {

struct Spin_Lock {
    bool state = false;
};

NOSTD_API void lock(Spin_Lock *spin) noexcept;
[[nodiscard]] NOSTD_API bool try_lock(Spin_Lock *spin) noexcept;
NOSTD_API void lock_for(Spin_Lock *spin, Duration duration) noexcept;
[[nodiscard]] NOSTD_API bool try_lock_for(Spin_Lock *spin, Duration duration) noexcept;
NOSTD_API void lock_until(Spin_Lock *spin, Monotonic_Time deadline) noexcept;
[[nodiscard]] NOSTD_API bool try_lock_until(Spin_Lock *spin, Monotonic_Time deadline) noexcept;
NOSTD_API void unlock(Spin_Lock *spin) noexcept;

// Releases the lock when it is held. Returns false when it was already free.
[[nodiscard]] NOSTD_API bool try_unlock(Spin_Lock *spin) noexcept;

} // namespace nostd
