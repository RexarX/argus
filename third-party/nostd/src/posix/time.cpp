#include <nostd/time.hpp>

#include <nostd/assert.hpp>
#include <nostd/panic.hpp>
#include <nostd/types.hpp>

#include <errno.h>
#include <time.h>

namespace nostd {

namespace {

[[nodiscard]] bool split_unix_time(System_Time time, s64 *seconds, s64 *fraction) noexcept {
    s64 whole = time.nanoseconds / NANOSECONDS_PER_SECOND;
    s64 part  = time.nanoseconds % NANOSECONDS_PER_SECOND;
    if (part < 0) {
        if (whole == S64_MIN) return false;
        part += NANOSECONDS_PER_SECOND;
        whole -= 1;
    }
    *seconds  = whole;
    *fraction = part;
    return true;
}

[[nodiscard]] bool fits_time_t(s64 seconds, time_t *out) noexcept {
    const time_t ticks = static_cast<time_t>(seconds);
    if (static_cast<s64>(ticks) != seconds) return false;
    *out = ticks;
    return true;
}

} // namespace

Monotonic_Time now_monotonic() noexcept {
    struct timespec spec = {};
    if (clock_gettime(CLOCK_MONOTONIC, &spec) != 0) [[unlikely]] {
        NOSTD_PANIC("Monotonic clock failed!");
    }
    const System_Time combined = system_time_from_unix(static_cast<s64>(spec.tv_sec), static_cast<s64>(spec.tv_nsec));
    return Monotonic_Time{combined.nanoseconds};
}

System_Time now_system() noexcept {
    struct timespec spec = {};
    if (clock_gettime(CLOCK_REALTIME, &spec) != 0) [[unlikely]] {
        NOSTD_PANIC("System clock failed!");
    }
    return system_time_from_unix(static_cast<s64>(spec.tv_sec), static_cast<s64>(spec.tv_nsec));
}

bool try_local_calendar(System_Time time, Calendar_Time *calendar) noexcept {
    NOSTD_ASSERT(calendar != nullptr);

    s64 seconds  = 0;
    s64 fraction = 0;
    if (!split_unix_time(time, &seconds, &fraction)) return false;

    time_t ticks = 0;
    if (!fits_time_t(seconds, &ticks)) return false;

    struct tm fields = {};
    if (localtime_r(&ticks, &fields) == nullptr) return false;

    calendar->year       = fields.tm_year + 1900;
    calendar->month      = static_cast<u8>(fields.tm_mon + 1);
    calendar->day        = static_cast<u8>(fields.tm_mday);
    calendar->hour       = static_cast<u8>(fields.tm_hour);
    calendar->minute     = static_cast<u8>(fields.tm_min);
    calendar->second     = static_cast<u8>(fields.tm_sec);
    calendar->nanosecond = static_cast<u32>(fraction);
    calendar->weekday    = static_cast<u8>(fields.tm_wday);
    calendar->zone       = Time_Zone::LOCAL;
    return true;
}

bool try_from_local_calendar(const Calendar_Time &calendar, System_Time *time) noexcept {
    NOSTD_ASSERT(time != nullptr);

    System_Time ignored;
    if (!try_from_utc_calendar(calendar, &ignored)) return false;

    const s64 year_offset = static_cast<s64>(calendar.year) - 1900;
    if (year_offset < S32_MIN || year_offset > S32_MAX) return false;

    struct tm fields = {};
    fields.tm_year  = static_cast<int>(year_offset);
    fields.tm_mon   = static_cast<int>(calendar.month) - 1;
    fields.tm_mday  = static_cast<int>(calendar.day);
    fields.tm_hour  = static_cast<int>(calendar.hour);
    fields.tm_min   = static_cast<int>(calendar.minute);
    fields.tm_sec   = static_cast<int>(calendar.second);
    fields.tm_isdst = -1;
    const struct tm requested = fields;

    errno = 0;
    const time_t seconds = mktime(&fields);
    if (seconds == static_cast<time_t>(-1) && errno != 0) return false;
    if (fields.tm_year != requested.tm_year || fields.tm_mon != requested.tm_mon ||
            fields.tm_mday != requested.tm_mday || fields.tm_hour != requested.tm_hour ||
            fields.tm_min != requested.tm_min || fields.tm_sec != requested.tm_sec) {
        return false;
    }

    s64 combined = 0;
    if (!detail::try_combine_nanoseconds(static_cast<s64>(seconds), static_cast<s64>(calendar.nanosecond), &combined)) {
        return false;
    }
    time->nanoseconds = combined;
    return true;
}

} // namespace nostd
