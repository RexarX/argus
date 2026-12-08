#pragma once

// Durations and clock readings are a signed nanosecond count. That covers about
// 1678 through 2262. UTC conversion does not apply leap seconds.
// Monotonic_Time and System_Time are different clocks and do not share an epoch.

#include <nostd/assert.hpp>
#include <nostd/checked.hpp>
#include <nostd/format.hpp>
#include <nostd/panic.hpp>
#include <nostd/platform.hpp>
#include <nostd/types.hpp>

namespace nostd {

inline constexpr s64 NANOSECONDS_PER_MICROSECOND = 1000;
inline constexpr s64 NANOSECONDS_PER_MILLISECOND = 1000000;
inline constexpr s64 NANOSECONDS_PER_SECOND      = 1000000000;

struct Duration {
    s64 nanoseconds = 0;
};

struct Monotonic_Time {
    s64 nanoseconds = 0;
};

struct Timer {
    Monotonic_Time start_time;
    bool running = false;
};

// Nanoseconds since 1970-01-01 00:00:00 UTC. The value can move backward.
struct System_Time {
    s64 nanoseconds = 0;
};

enum class Time_Zone : u8 {
    UTC,
    LOCAL,
};

// month and day start at 1. weekday is 0 for Sunday. A zero value is unset.
struct Calendar_Time {
    s32 year       = 0;
    u8 month       = 0;
    u8 day         = 0;
    u8 hour        = 0;
    u8 minute      = 0;
    u8 second      = 0;
    u32 nanosecond = 0;
    u8 weekday     = 0;
    Time_Zone zone = Time_Zone::UTC;
};

namespace detail {

inline constexpr s64 NANOSECONDS_PER_DAY = 86400ll * NANOSECONDS_PER_SECOND;

[[nodiscard]] constexpr bool try_combine_nanoseconds(s64 seconds, s64 nanoseconds, s64 *result) noexcept {
    s64 extra_seconds = nanoseconds / NANOSECONDS_PER_SECOND;
    s64 rest          = nanoseconds % NANOSECONDS_PER_SECOND;
    if (rest < 0) {
        rest += NANOSECONDS_PER_SECOND;
        if (extra_seconds == S64_MIN) return false;
        extra_seconds -= 1;
    }

    s64 total_seconds = 0;
    if (!try_add(&total_seconds, seconds, extra_seconds)) return false;
    s64 scaled = 0;
    if (!try_multiply(&scaled, total_seconds, NANOSECONDS_PER_SECOND)) return false;
    return try_add(result, scaled, rest);
}

[[nodiscard]] constexpr bool try_unix_nanoseconds_from_file_time(u64 ticks, s64 *nanoseconds) noexcept {
    constexpr u64 epoch_seconds     = 11644473600ull;
    constexpr u64 ticks_per_second  = 10000000ull;
    const u64 seconds               = ticks / ticks_per_second;
    const u64 leftover              = ticks % ticks_per_second;
    const s64 fraction              = static_cast<s64>(leftover) * 100;

    if (seconds < epoch_seconds) {
        const u64 before = epoch_seconds - seconds;
        s64 scaled       = 0;
        if (!try_multiply(&scaled, static_cast<s64>(before), NANOSECONDS_PER_SECOND)) return false;
        return try_subtract(nanoseconds, fraction, scaled);
    }

    const u64 after = seconds - epoch_seconds;
    s64 scaled      = 0;
    if (!try_multiply(&scaled, static_cast<s64>(after), NANOSECONDS_PER_SECOND)) return false;
    return try_add(nanoseconds, scaled, fraction);
}

[[nodiscard]] constexpr bool is_leap_year(s32 year) noexcept {
    if (year % 4 != 0)   return false;
    if (year % 100 != 0) return true;
    return year % 400 == 0;
}

[[nodiscard]] constexpr u8 days_in_month(s32 year, u8 month) noexcept {
    constexpr u8 days[13] = {0, 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (month == 2 && is_leap_year(year)) return 29;
    return days[month];
}

// Howard Hinnant, public domain civil-from-days. Days are since 1970-01-01.
[[nodiscard]] constexpr s64 days_from_civil(s32 year, u32 month, u32 day) noexcept {
    const s32 shifted        = year - (month <= 2 ? 1 : 0);
    const s32 era            = (shifted >= 0 ? shifted : shifted - 399) / 400;
    const u32 yoe            = static_cast<u32>(shifted - era * 400);
    const s32 adjusted_month = static_cast<s32>(month) + (month > 2 ? -3 : 9);
    const u32 day_of_year    = static_cast<u32>((153 * adjusted_month + 2) / 5 + static_cast<s32>(day) - 1);
    const u32 day_of_era     = yoe * 365 + yoe / 4 - yoe / 100 + day_of_year;
    return static_cast<s64>(era) * 146097 + static_cast<s64>(day_of_era) - 719468;
}

constexpr void civil_from_days(s64 days, s32 *year, u32 *month, u32 *day) noexcept {
    const s64 shifted     = days + 719468;
    const s64 era         = (shifted >= 0 ? shifted : shifted - 146096) / 146097;
    const u32 day_of_era  = static_cast<u32>(shifted - era * 146097);
    const u32 year_of_era = (day_of_era - day_of_era / 1460 + day_of_era / 36524 - day_of_era / 146096) / 365;
    const s32 year_base   = static_cast<s32>(year_of_era) + static_cast<s32>(era) * 400;
    const u32 day_of_year = day_of_era - (365 * year_of_era + year_of_era / 4 - year_of_era / 100);
    const u32 month_part  = (5 * day_of_year + 2) / 153;
    const u32 day_value   = day_of_year - (153 * month_part + 2) / 5 + 1;
    const u32 month_value = month_part < 10 ? month_part + 3 : month_part - 9;
    *year                 = year_base + (month_value <= 2 ? 1 : 0);
    *month                = month_value;
    *day                  = day_value;
}

[[nodiscard]] constexpr s64 scale_to_nanoseconds(s64 count, s64 unit) noexcept {
    s64 scaled = 0;
    if (!try_multiply(&scaled, count, unit)) [[unlikely]] {
        NOSTD_ASSERT(false, "Duration overflow: % * %!", count, unit);
        NOSTD_PANIC("Duration overflow!");
    }
    return scaled;
}

template <typename Char>
constexpr void append_calendar(
        Basic_Format_Buffer<Char> *buffer,
        const Calendar_Time &calendar,
        bool utc_suffix) noexcept {
    Integer_Spec year_digits{};
    year_digits.min_digits = 4;
    Integer_Spec two_digits{};
    two_digits.min_digits = 2;
    Integer_Spec fraction_digits{};
    fraction_digits.min_digits = 9;

    append_s64(buffer, calendar.year, year_digits);
    append(buffer, static_cast<Char>('-'));
    append_u64(buffer, calendar.month, two_digits);
    append(buffer, static_cast<Char>('-'));
    append_u64(buffer, calendar.day, two_digits);
    append(buffer, static_cast<Char>('T'));
    append_u64(buffer, calendar.hour, two_digits);
    append(buffer, static_cast<Char>(':'));
    append_u64(buffer, calendar.minute, two_digits);
    append(buffer, static_cast<Char>(':'));
    append_u64(buffer, calendar.second, two_digits);
    append(buffer, static_cast<Char>('.'));
    append_u64(buffer, calendar.nanosecond, fraction_digits);
    if (utc_suffix) append(buffer, static_cast<Char>('Z'));
}

} // namespace detail

[[nodiscard]] constexpr Duration nanoseconds(s64 count) noexcept {
    return {.nanoseconds = count};
}

[[nodiscard]] constexpr Duration microseconds(s64 count) noexcept {
    return {.nanoseconds = detail::scale_to_nanoseconds(count, NANOSECONDS_PER_MICROSECOND)};
}

[[nodiscard]] constexpr Duration milliseconds(s64 count) noexcept {
    return {.nanoseconds = detail::scale_to_nanoseconds(count, NANOSECONDS_PER_MILLISECOND)};
}

[[nodiscard]] constexpr Duration seconds(s64 count) noexcept {
    return {.nanoseconds = detail::scale_to_nanoseconds(count, NANOSECONDS_PER_SECOND)};
}

[[nodiscard]] constexpr Duration duration_from_f64_seconds(f64 seconds) noexcept {
    const bool finite = seconds == seconds && seconds <= F64_MAX && seconds >= -F64_MAX;
    if (!finite) [[unlikely]] {
        NOSTD_ASSERT(false, "Duration is not finite!");
        NOSTD_PANIC("Duration is not finite!");
    }

    const f64 nanos = seconds * 1000000000.0;
    constexpr f64 limit = 9223372036854775808.0;
    if (nanos >= limit || nanos < -limit) [[unlikely]] {
        NOSTD_ASSERT(false, "Duration overflow!");
        NOSTD_PANIC("Duration overflow!");
    }

    const f64 rounded = nanos >= 0.0 ? nanos + 0.5 : nanos - 0.5;
    return {.nanoseconds = static_cast<s64>(rounded)};
}

[[nodiscard]] constexpr System_Time system_time_from_unix(s64 seconds, s64 nanoseconds) noexcept {
    s64 combined = 0;
    if (!detail::try_combine_nanoseconds(seconds, nanoseconds, &combined)) [[unlikely]] {
        NOSTD_ASSERT(false, "System time overflow!");
        NOSTD_PANIC("System time overflow!");
    }
    return {.nanoseconds = combined};
}

// `ticks` are Windows FILETIME units, 100 nanoseconds since 1601-01-01 UTC.
[[nodiscard]] constexpr System_Time system_time_from_file_time(u64 ticks) noexcept {
    s64 nanoseconds = 0;
    if (!detail::try_unix_nanoseconds_from_file_time(ticks, &nanoseconds)) [[unlikely]] {
        NOSTD_ASSERT(false, "System time overflow!");
        NOSTD_PANIC("System time overflow!");
    }
    return {.nanoseconds = nanoseconds};
}

[[nodiscard]] NOSTD_API Monotonic_Time now_monotonic() noexcept;
[[nodiscard]] NOSTD_API System_Time now_system() noexcept;

[[nodiscard]] constexpr Calendar_Time to_utc_calendar(System_Time time) noexcept {
    s64 days        = time.nanoseconds / detail::NANOSECONDS_PER_DAY;
    s64 time_of_day = time.nanoseconds % detail::NANOSECONDS_PER_DAY;
    if (time_of_day < 0) {
        time_of_day += detail::NANOSECONDS_PER_DAY;
        days -= 1;
    }

    s32 year  = 0;
    u32 month = 0;
    u32 day   = 0;
    detail::civil_from_days(days, &year, &month, &day);

    const s64 seconds = time_of_day / NANOSECONDS_PER_SECOND;
    s64 weekday       = (days + 4) % 7;
    if (weekday < 0) weekday += 7;

    Calendar_Time calendar{};
    calendar.year       = year;
    calendar.month      = static_cast<u8>(month);
    calendar.day        = static_cast<u8>(day);
    calendar.hour       = static_cast<u8>(seconds / 3600);
    calendar.minute     = static_cast<u8>((seconds % 3600) / 60);
    calendar.second     = static_cast<u8>(seconds % 60);
    calendar.nanosecond = static_cast<u32>(time_of_day % NANOSECONDS_PER_SECOND);
    calendar.weekday    = static_cast<u8>(weekday);
    calendar.zone       = Time_Zone::UTC;
    return calendar;
}

// The fields are read as UTC. `zone` is not consulted. False leaves `time` unchanged.
[[nodiscard]] constexpr bool try_from_utc_calendar(const Calendar_Time &calendar, System_Time *time) noexcept {
    NOSTD_ASSERT(time != nullptr);
    if (calendar.month < 1 || calendar.month > 12) return false;
    if (calendar.day < 1 || calendar.day > detail::days_in_month(calendar.year, calendar.month)) return false;
    if (calendar.hour > 23 || calendar.minute > 59 || calendar.second > 59) return false;
    if (calendar.nanosecond > 999999999u) return false;

    const s64 days = detail::days_from_civil(calendar.year, calendar.month, calendar.day);
    s64 seconds    = 0;
    if (!try_multiply(&seconds, days, 86400ll)) return false;
    if (!try_add(&seconds, seconds, static_cast<s64>(calendar.hour) * 3600)) return false;
    if (!try_add(&seconds, seconds, static_cast<s64>(calendar.minute) * 60)) return false;
    if (!try_add(&seconds, seconds, static_cast<s64>(calendar.second))) return false;

    s64 nanoseconds = 0;
    if (!detail::try_combine_nanoseconds(seconds, static_cast<s64>(calendar.nanosecond), &nanoseconds)) {
        return false;
    }
    time->nanoseconds = nanoseconds;
    return true;
}

[[nodiscard]] constexpr System_Time from_utc_calendar(const Calendar_Time &calendar) noexcept {
    System_Time time{};
    if (!try_from_utc_calendar(calendar, &time)) [[unlikely]] {
        NOSTD_ASSERT(
                false,
                "Invalid calendar time: %-%-% %:%:%.%!",
                calendar.year,
                calendar.month,
                calendar.day,
                calendar.hour,
                calendar.minute,
                calendar.second,
                calendar.nanosecond);
        NOSTD_PANIC("Invalid calendar time!");
    }
    return time;
}

[[nodiscard]] NOSTD_API bool try_local_calendar(System_Time time, Calendar_Time *calendar) noexcept;
[[nodiscard]] NOSTD_API bool try_from_local_calendar(const Calendar_Time &calendar, System_Time *time) noexcept;

constexpr Duration &operator+=(Duration &left, Duration right) noexcept {
    left.nanoseconds = add(left.nanoseconds, right.nanoseconds);
    return left;
}

constexpr Duration &operator-=(Duration &left, Duration right) noexcept {
    left.nanoseconds = subtract(left.nanoseconds, right.nanoseconds);
    return left;
}

[[nodiscard]] constexpr Duration operator+(Duration left, Duration right) noexcept {
    left += right;
    return left;
}

[[nodiscard]] constexpr Duration operator-(Duration left, Duration right) noexcept {
    left -= right;
    return left;
}

[[nodiscard]] constexpr bool operator==(Duration left, Duration right) noexcept {
    return left.nanoseconds == right.nanoseconds;
}

[[nodiscard]] constexpr bool operator!=(Duration left, Duration right) noexcept {
    return left.nanoseconds != right.nanoseconds;
}

[[nodiscard]] constexpr bool operator<(Duration left, Duration right) noexcept {
    return left.nanoseconds < right.nanoseconds;
}

[[nodiscard]] constexpr bool operator>(Duration left, Duration right) noexcept {
    return left.nanoseconds > right.nanoseconds;
}

[[nodiscard]] constexpr bool operator<=(Duration left, Duration right) noexcept {
    return left.nanoseconds <= right.nanoseconds;
}

[[nodiscard]] constexpr bool operator>=(Duration left, Duration right) noexcept {
    return left.nanoseconds >= right.nanoseconds;
}

[[nodiscard]] constexpr Duration operator-(Monotonic_Time left, Monotonic_Time right) noexcept {
    return {.nanoseconds = subtract(left.nanoseconds, right.nanoseconds)};
}

constexpr Monotonic_Time &operator+=(Monotonic_Time &time, Duration span) noexcept {
    time.nanoseconds = add(time.nanoseconds, span.nanoseconds);
    return time;
}

constexpr Monotonic_Time &operator-=(Monotonic_Time &time, Duration span) noexcept {
    time.nanoseconds = subtract(time.nanoseconds, span.nanoseconds);
    return time;
}

[[nodiscard]] constexpr Monotonic_Time operator+(Monotonic_Time time, Duration span) noexcept {
    time += span;
    return time;
}

[[nodiscard]] constexpr Monotonic_Time operator+(Duration span, Monotonic_Time time) noexcept {
    return time + span;
}

[[nodiscard]] constexpr Monotonic_Time operator-(Monotonic_Time time, Duration span) noexcept {
    time -= span;
    return time;
}

[[nodiscard]] constexpr bool operator==(Monotonic_Time left, Monotonic_Time right) noexcept {
    return left.nanoseconds == right.nanoseconds;
}

[[nodiscard]] constexpr bool operator!=(Monotonic_Time left, Monotonic_Time right) noexcept {
    return left.nanoseconds != right.nanoseconds;
}

[[nodiscard]] constexpr bool operator<(Monotonic_Time left, Monotonic_Time right) noexcept {
    return left.nanoseconds < right.nanoseconds;
}

[[nodiscard]] constexpr bool operator>(Monotonic_Time left, Monotonic_Time right) noexcept {
    return left.nanoseconds > right.nanoseconds;
}

[[nodiscard]] constexpr bool operator<=(Monotonic_Time left, Monotonic_Time right) noexcept {
    return left.nanoseconds <= right.nanoseconds;
}

[[nodiscard]] constexpr bool operator>=(Monotonic_Time left, Monotonic_Time right) noexcept {
    return left.nanoseconds >= right.nanoseconds;
}

// Starting a timer again restarts it. A reset timer reports zero elapsed time.
inline void start(Timer *timer) noexcept {
    NOSTD_ASSERT(timer != nullptr);
    timer->start_time = now_monotonic();
    timer->running    = true;
}

constexpr void reset(Timer *timer) noexcept {
    NOSTD_ASSERT(timer != nullptr);
    *timer = {};
}

[[nodiscard]] inline Duration get_time(const Timer &timer) noexcept {
    if (!timer.running) return {};
    return now_monotonic() - timer.start_time;
}

[[nodiscard]] constexpr Monotonic_Time get_start(const Timer &timer) noexcept {
    return timer.start_time;
}

[[nodiscard]] constexpr Duration operator-(System_Time left, System_Time right) noexcept {
    return {.nanoseconds = subtract(left.nanoseconds, right.nanoseconds)};
}

constexpr System_Time &operator+=(System_Time &time, Duration span) noexcept {
    time.nanoseconds = add(time.nanoseconds, span.nanoseconds);
    return time;
}

constexpr System_Time &operator-=(System_Time &time, Duration span) noexcept {
    time.nanoseconds = subtract(time.nanoseconds, span.nanoseconds);
    return time;
}

[[nodiscard]] constexpr System_Time operator+(System_Time time, Duration span) noexcept {
    time += span;
    return time;
}

[[nodiscard]] constexpr System_Time operator+(Duration span, System_Time time) noexcept {
    return time + span;
}

[[nodiscard]] constexpr System_Time operator-(System_Time time, Duration span) noexcept {
    time -= span;
    return time;
}

[[nodiscard]] constexpr bool operator==(System_Time left, System_Time right) noexcept {
    return left.nanoseconds == right.nanoseconds;
}

[[nodiscard]] constexpr bool operator!=(System_Time left, System_Time right) noexcept {
    return left.nanoseconds != right.nanoseconds;
}

[[nodiscard]] constexpr bool operator<(System_Time left, System_Time right) noexcept {
    return left.nanoseconds < right.nanoseconds;
}

[[nodiscard]] constexpr bool operator>(System_Time left, System_Time right) noexcept {
    return left.nanoseconds > right.nanoseconds;
}

[[nodiscard]] constexpr bool operator<=(System_Time left, System_Time right) noexcept {
    return left.nanoseconds <= right.nanoseconds;
}

[[nodiscard]] constexpr bool operator>=(System_Time left, System_Time right) noexcept {
    return left.nanoseconds >= right.nanoseconds;
}

[[nodiscard]] constexpr s64 to_nanoseconds(Duration duration) noexcept {
    return duration.nanoseconds;
}

[[nodiscard]] constexpr s64 to_microseconds(Duration duration) noexcept {
    return duration.nanoseconds / NANOSECONDS_PER_MICROSECOND;
}

[[nodiscard]] constexpr s64 to_milliseconds(Duration duration) noexcept {
    return duration.nanoseconds / NANOSECONDS_PER_MILLISECOND;
}

[[nodiscard]] constexpr s64 to_seconds(Duration duration) noexcept {
    return duration.nanoseconds / NANOSECONDS_PER_SECOND;
}

[[nodiscard]] constexpr f64 to_f64_seconds(Duration duration) noexcept {
    return static_cast<f64>(duration.nanoseconds) / 1000000000.0;
}

template <typename Char>
constexpr void format_one(Basic_Format_Buffer<Char> *buffer, const Duration &value) noexcept {
    NOSTD_ASSERT(buffer != nullptr);

    const bool negative = value.nanoseconds < 0;
    const u64 magnitude = negative
            ? static_cast<u64>(-(value.nanoseconds + 1)) + 1
            : static_cast<u64>(value.nanoseconds);

    u64 count = magnitude;
    const char *suffix = "ns";
    if (magnitude % static_cast<u64>(NANOSECONDS_PER_SECOND) == 0) {
        count  = magnitude / static_cast<u64>(NANOSECONDS_PER_SECOND);
        suffix = "s";
    } else if (magnitude % static_cast<u64>(NANOSECONDS_PER_MILLISECOND) == 0) {
        count  = magnitude / static_cast<u64>(NANOSECONDS_PER_MILLISECOND);
        suffix = "ms";
    } else if (magnitude % static_cast<u64>(NANOSECONDS_PER_MICROSECOND) == 0) {
        count  = magnitude / static_cast<u64>(NANOSECONDS_PER_MICROSECOND);
        suffix = "us";
    }

    if (negative) append(buffer, static_cast<Char>('-'));
    append_u64(buffer, count);
    const usize suffix_size = suffix[1] == '\0' ? 1 : 2;
    append_ascii(buffer, suffix, suffix_size);
}

template <typename Char>
constexpr void format_one(Basic_Format_Buffer<Char> *buffer, Monotonic_Time value) noexcept {
    NOSTD_ASSERT(buffer != nullptr);
    append_s64(buffer, value.nanoseconds);
    append_ascii(buffer, "ns");
}

template <typename Char>
constexpr void format_one(Basic_Format_Buffer<Char> *buffer, System_Time value) noexcept {
    NOSTD_ASSERT(buffer != nullptr);
    detail::append_calendar(buffer, to_utc_calendar(value), true);
}

template <typename Char>
constexpr void format_one(Basic_Format_Buffer<Char> *buffer, const Calendar_Time &value) noexcept {
    NOSTD_ASSERT(buffer != nullptr);
    detail::append_calendar(buffer, value, value.zone == Time_Zone::UTC);
}

} // namespace nostd
