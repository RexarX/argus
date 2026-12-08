#include <nostd/sleep.hpp>
#include <nostd/time.hpp>

#include "check.hpp"

using namespace nostd;

void test_sleep() {
    const Monotonic_Time zero_start = now_monotonic();
    sleep(nanoseconds(0));
    sleep_for(microseconds(0));
    sleep_precise(milliseconds(0));
    sleep_for_precise(seconds(0));
    CHECK(now_monotonic() - zero_start < milliseconds(200));

    const Monotonic_Time coarse_start = now_monotonic();
    sleep(milliseconds(20));
    const Duration coarse = now_monotonic() - coarse_start;
    CHECK(coarse >= milliseconds(10));
    CHECK(coarse < milliseconds(500));

    const Monotonic_Time for_start = now_monotonic();
    sleep_for(milliseconds(20));
    const Duration slept_for = now_monotonic() - for_start;
    CHECK(slept_for >= milliseconds(10));
    CHECK(slept_for < milliseconds(500));

    const Monotonic_Time until_deadline = now_monotonic() + milliseconds(20);
    sleep_until(until_deadline);
    CHECK(now_monotonic() + milliseconds(15) >= until_deadline);

    const Monotonic_Time precise_start = now_monotonic();
    sleep_precise(milliseconds(20));
    const Duration precise = now_monotonic() - precise_start;
    CHECK(precise >= milliseconds(20));
    CHECK(precise < milliseconds(200));

    const Monotonic_Time precise_for_start = now_monotonic();
    sleep_for_precise(milliseconds(20));
    const Duration precise_for = now_monotonic() - precise_for_start;
    CHECK(precise_for >= milliseconds(20));
    CHECK(precise_for < milliseconds(200));

    const Monotonic_Time precise_deadline = now_monotonic() + milliseconds(20);
    sleep_until_precise(precise_deadline);
    CHECK(now_monotonic() >= precise_deadline);
}
