#pragma once

#include <nostd/platform.hpp>
#include <nostd/time.hpp>

namespace nostd {

// Coarse sleeps are one operating-system sleep. Precise sleeps are shorter
// sleeps followed by a pause loop, and they do not return before the deadline.

NOSTD_API void sleep(Duration duration) noexcept;
NOSTD_API void sleep_until(Monotonic_Time deadline) noexcept;
NOSTD_API void sleep_for(Duration duration) noexcept;
NOSTD_API void sleep_precise(Duration duration) noexcept;
NOSTD_API void sleep_until_precise(Monotonic_Time deadline) noexcept;
NOSTD_API void sleep_for_precise(Duration duration) noexcept;

} // namespace nostd
