#include <nostd/format.hpp>
#include <nostd/time.hpp>

#include "check.hpp"

using namespace nostd;

namespace {

template <typename Text>
constexpr bool formatted_as(const Text &text, const char *expected) noexcept {
    usize length = 0;
    while (expected[length] != '\0') {
        length += 1;
    }
    if (text.size != length || text.error != Format_Error::NONE) return false;
    for (usize index = 0; index < length; index += 1) {
        if (text.data[index] != expected[index]) return false;
    }
    return text.data[length] == '\0';
}

constexpr bool time_values_work() noexcept {
    if (nanoseconds(20).nanoseconds != 20) return false;
    if (microseconds(1500).nanoseconds != 1500000) return false;
    if (milliseconds(1).nanoseconds != 1000000) return false;
    if (seconds(2).nanoseconds != 2000000000) return false;
    if (seconds(-2).nanoseconds != -2000000000) return false;
    if (to_nanoseconds(seconds(2)) != 2000000000) return false;
    if (to_microseconds(nanoseconds(2500)) != 2) return false;
    if (to_microseconds(nanoseconds(-2500)) != -2) return false;
    if (to_milliseconds(seconds(2)) != 2000) return false;
    if (to_seconds(milliseconds(2500)) != 2) return false;
    if (to_f64_seconds(seconds(2)) != 2.0) return false;
    if (duration_from_f64_seconds(1.5).nanoseconds != 1500000000) return false;
    if (duration_from_f64_seconds(-0.5).nanoseconds != -500000000) return false;

    if ((seconds(1) + milliseconds(500)).nanoseconds != 1500000000) return false;
    if ((seconds(1) - milliseconds(250)).nanoseconds != 750000000) return false;
    Duration span = seconds(1);
    span += milliseconds(500);
    if (span.nanoseconds != 1500000000) return false;
    span -= milliseconds(250);
    if (span.nanoseconds != 1250000000) return false;
    Monotonic_Time clock{10};
    clock += seconds(1);
    clock -= milliseconds(1);
    if (clock.nanoseconds != 10 + 1000000000 - 1000000) return false;
    System_Time wall = system_time_from_unix(50, 0);
    wall += seconds(2);
    wall -= milliseconds(500);
    if (wall.nanoseconds != 51500000000) return false;
    if (!(seconds(1) > milliseconds(1))) return false;
    if (seconds(1) != milliseconds(1000)) return false;
    if (seconds(1) == milliseconds(1)) return false;

    const Monotonic_Time earlier{40};
    const Monotonic_Time later{100};
    if ((later - earlier).nanoseconds != 60) return false;
    if ((earlier + seconds(1)).nanoseconds != 1000000040) return false;
    if (!(later > earlier) || earlier == later) return false;

    const System_Time epoch{};
    const Calendar_Time epoch_date = to_utc_calendar(epoch);
    if (epoch_date.year != 1970 || epoch_date.month != 1 || epoch_date.day != 1) return false;
    if (epoch_date.hour != 0 || epoch_date.minute != 0 || epoch_date.second != 0) return false;
    if (epoch_date.nanosecond != 0 || epoch_date.weekday != 4 || epoch_date.zone != Time_Zone::UTC) return false;
    if (from_utc_calendar(epoch_date).nanoseconds != 0) return false;

    const System_Time before = system_time_from_unix(0, -1);
    const Calendar_Time new_year_eve = to_utc_calendar(before);
    if (new_year_eve.year != 1969 || new_year_eve.month != 12 || new_year_eve.day != 31) return false;
    if (new_year_eve.hour != 23 || new_year_eve.minute != 59 || new_year_eve.second != 59) return false;
    if (new_year_eve.nanosecond != 999999999u || new_year_eve.weekday != 3) return false;

    const System_Time y2k = system_time_from_unix(946684800, 0);
    const Calendar_Time y2k_date = to_utc_calendar(y2k);
    if (y2k_date.year != 2000 || y2k_date.month != 1 || y2k_date.day != 1 || y2k_date.weekday != 6) return false;

    const System_Time billion = system_time_from_unix(1000000000, 0);
    const Calendar_Time billion_date = to_utc_calendar(billion);
    if (billion_date.year != 2001 || billion_date.month != 9 || billion_date.day != 9) return false;
    if (billion_date.hour != 1 || billion_date.minute != 46 || billion_date.second != 40) return false;
    if (from_utc_calendar(billion_date).nanoseconds != billion.nanoseconds) return false;

    Calendar_Time leap{};
    leap.year  = 2000;
    leap.month = 2;
    leap.day   = 29;
    leap.hour  = 12;
    const System_Time leap_time = from_utc_calendar(leap);
    const Calendar_Time leap_back = to_utc_calendar(leap_time);
    if (leap_back.year != 2000 || leap_back.month != 2 || leap_back.day != 29 || leap_back.hour != 12) return false;

    Calendar_Time not_leap{};
    not_leap.year  = 1900;
    not_leap.month = 2;
    not_leap.day   = 29;
    System_Time rejected{};
    if (try_from_utc_calendar(not_leap, &rejected)) return false;

    if (!formatted_as(format("%", seconds(2)), "2s")) return false;
    if (!formatted_as(format("%", microseconds(1500)), "1500us")) return false;
    if (!formatted_as(format("%", milliseconds(1)), "1ms")) return false;
    if (!formatted_as(format("%", nanoseconds(20)), "20ns")) return false;
    if (!formatted_as(format("%", seconds(0)), "0s")) return false;
    if (!formatted_as(format("%", seconds(-2)), "-2s")) return false;
    if (!formatted_as(format("%", Monotonic_Time{20}), "20ns")) return false;
    if (!formatted_as(format("%", epoch), "1970-01-01T00:00:00.000000000Z")) return false;

    Calendar_Time local{};
    local.year       = 2020;
    local.month      = 1;
    local.day        = 2;
    local.hour       = 3;
    local.minute     = 4;
    local.second     = 5;
    local.nanosecond = 6;
    local.zone       = Time_Zone::LOCAL;
    if (!formatted_as(format("%", local), "2020-01-02T03:04:05.000000006")) return false;

    if (system_time_from_file_time(11644473600ull * 10000000ull).nanoseconds != 0) return false;
    if (system_time_from_file_time(11644473600ull * 10000000ull + 1).nanoseconds != 100) return false;
    if (system_time_from_file_time(11644473600ull * 10000000ull - 1).nanoseconds != -100) return false;
    if (system_time_from_file_time((11644473600ull - 1) * 10000000ull).nanoseconds != -1000000000) return false;
    return true;
}

} // namespace

static_assert(time_values_work());

void test_time() {
    CHECK(time_values_work());

    Calendar_Time recent{};
    recent.year  = 2020;
    recent.month = 1;
    recent.day   = 1;
    CHECK(now_system() > from_utc_calendar(recent));

    const Monotonic_Time first  = now_monotonic();
    const Monotonic_Time second = now_monotonic();
    CHECK(second >= first);

    Timer timer{};
    CHECK(get_start(timer) == Monotonic_Time{});
    CHECK(get_time(timer) == Duration{});
    const Monotonic_Time before_start = now_monotonic();
    start(&timer);
    const Monotonic_Time after_start = now_monotonic();
    CHECK(get_start(timer) >= before_start);
    CHECK(get_start(timer) <= after_start);
    const Duration elapsed = get_time(timer);
    const Monotonic_Time after_elapsed = now_monotonic();
    CHECK(elapsed >= Duration{});
    CHECK(elapsed <= after_elapsed - get_start(timer));
    start(&timer);
    CHECK(get_start(timer) >= after_start);
    reset(&timer);
    CHECK(get_start(timer) == Monotonic_Time{});
    CHECK(get_time(timer) == Duration{});
    start(&timer);
    CHECK(get_start(timer) >= after_start);

    Calendar_Time local{};
    const System_Time sample = now_system();
    CHECK(try_local_calendar(sample, &local));
    CHECK(local.zone == Time_Zone::LOCAL);
    CHECK(local.month >= 1 && local.month <= 12);
    CHECK(local.day >= 1 && local.day <= 31);

    System_Time restored{};
    CHECK(try_from_local_calendar(local, &restored));
    const Duration drift = sample - restored;
    const s64 gap        = drift.nanoseconds < 0 ? -drift.nanoseconds : drift.nanoseconds;
    CHECK(gap < NANOSECONDS_PER_SECOND);

    const System_Time future = system_time_from_unix(2208988800ll, 0); // 2040-01-01 UTC
    CHECK(try_local_calendar(future, &local));
    CHECK(try_from_local_calendar(local, &restored));
    CHECK(restored == future);
}
