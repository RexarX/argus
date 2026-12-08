#include <nostd/sleep.hpp>

#include <nostd/assert.hpp>
#include <nostd/native.hpp>
#include <nostd/platform.hpp>

#if NOSTD_OS_WINDOWS
#include "windows/sleep.hpp"
#else
#include "posix/sleep.hpp"
#endif

namespace nostd {

namespace {

[[nodiscard]] bool is_negative(Duration duration) noexcept {
    if (duration.nanoseconds >= 0) return false;
    NOSTD_ASSERT(false, "Sleep duration is negative: %!", duration.nanoseconds);
    return true;
}

} // namespace

void sleep(Duration duration) noexcept {
    sleep_for(duration);
}

void sleep_until(Monotonic_Time deadline) noexcept {
    const Monotonic_Time now = now_monotonic();
    if (now >= deadline) return;
    sleep_for(deadline - now);
}

void sleep_for(Duration duration) noexcept {
    if (is_negative(duration) || duration.nanoseconds == 0) return;
    native::sleep_span(duration);
}

void sleep_precise(Duration duration) noexcept {
    sleep_for_precise(duration);
}

void sleep_until_precise(Monotonic_Time deadline) noexcept {
    while (true) {
        const Monotonic_Time now = now_monotonic();
        if (now >= deadline) return;

        const Duration remaining = deadline - now;
        if (remaining.nanoseconds > NANOSECONDS_PER_MILLISECOND) {
            native::sleep_span(nanoseconds(remaining.nanoseconds / 2));
            continue;
        }

        while (now_monotonic() < deadline) {
            NOSTD_PAUSE_CPU();
        }
        return;
    }
}

void sleep_for_precise(Duration duration) noexcept {
    if (is_negative(duration) || duration.nanoseconds == 0) return;
    sleep_until_precise(now_monotonic() + duration);
}

} // namespace nostd
