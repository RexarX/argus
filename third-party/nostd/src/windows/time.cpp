#include <nostd/time.hpp>

#include <nostd/assert.hpp>
#include <nostd/checked.hpp>
#include <nostd/panic.hpp>
#include <nostd/windows.hpp>

#include "../windows_api.hpp"

#if defined(_MSC_VER)
#include <intrin.h>
#endif

namespace nostd {

using windows::Dword;
using windows::File_Time;
using windows::Large_Integer;
using windows::System_Fields;

namespace {

[[nodiscard]] u64 multiply_divide(u64 value, u64 factor, u64 divisor) noexcept {
    if (divisor == 0) [[unlikely]] {
        NOSTD_PANIC("Monotonic clock failed!");
    }
    if (value == 0 || factor == 0) return 0;
    if (value <= U64_MAX / factor) return (value * factor) / divisor;

#if defined(__SIZEOF_INT128__)
    const auto product  = static_cast<unsigned __int128>(value) * factor;
    const auto quotient = product / divisor;
    if (quotient > static_cast<unsigned __int128>(U64_MAX)) [[unlikely]] {
        NOSTD_PANIC("Monotonic clock failed!");
    }
    return static_cast<u64>(quotient);
#elif defined(_MSC_VER) && defined(_M_X64)
    unsigned __int64 high_product = 0;
    const unsigned __int64 low_product = _umul128(value, factor, &high_product);
    if (high_product >= divisor) [[unlikely]] {
        NOSTD_PANIC("Monotonic clock failed!");
    }
    unsigned __int64 remainder = 0;
    return _udiv128(high_product, low_product, divisor, &remainder);
#else
    const u64 value_low   = value & 0xFFFFFFFFull;
    const u64 value_high  = value >> 32;
    const u64 factor_low  = factor & 0xFFFFFFFFull;
    const u64 factor_high = factor >> 32;
    const u64 part0       = value_low * factor_low;
    const u64 part1       = value_low * factor_high;
    const u64 part2       = value_high * factor_low;
    const u64 part3       = value_high * factor_high;
    const u64 middle      = (part0 >> 32) + (part1 & 0xFFFFFFFFull) + (part2 & 0xFFFFFFFFull);
    const u64 low         = (part0 & 0xFFFFFFFFull) | (middle << 32);
    const u64 high        = part3 + (part1 >> 32) + (part2 >> 32) + (middle >> 32);

    u64 remainder_high = 0;
    u64 remainder_low  = 0;
    u64 quotient       = 0;
    for (s32 bit = 127; bit >= 0; bit -= 1) {
        remainder_high = (remainder_high << 1) | (remainder_low >> 63);
        remainder_low <<= 1;
        const u64 source_bit = bit >= 64 ? ((high >> (bit - 64)) & 1ull) : ((low >> bit) & 1ull);
        remainder_low |= source_bit;
        if (remainder_high == 0 && remainder_low < divisor) continue;

        if (remainder_low < divisor) remainder_high -= 1;
        remainder_low -= divisor;
        if (bit >= 64) [[unlikely]] {
            NOSTD_PANIC("Monotonic clock failed!");
        }
        quotient |= 1ull << static_cast<u32>(bit);
    }
    return quotient;
#endif
}

[[nodiscard]] s64 ticks_to_nanoseconds(u64 ticks, u64 frequency) noexcept {
    if (frequency == 0) [[unlikely]] {
        NOSTD_PANIC("Monotonic clock failed!");
    }

    constexpr u64 per_second = 1000000000ull;
    const u64 seconds        = ticks / frequency;
    const u64 remainder      = ticks % frequency;
    if (seconds > U64_MAX / per_second) [[unlikely]] {
        NOSTD_PANIC("Monotonic clock failed!");
    }

    const u64 scaled = seconds * per_second;
    const u64 extra  = multiply_divide(remainder, per_second, frequency);
    if (scaled > U64_MAX - extra || scaled + extra > static_cast<u64>(S64_MAX)) [[unlikely]] {
        NOSTD_PANIC("Monotonic clock failed!");
    }
    return static_cast<s64>(scaled + extra);
}

[[nodiscard]] bool write_file_time(System_Time time, File_Time *out) noexcept {
    constexpr u64 epoch_ticks = 11644473600ull * 10000000ull;
    s64 units                 = time.nanoseconds / 100;
    if (time.nanoseconds % 100 < 0) {
        if (units == S64_MIN) return false;
        units -= 1;
    }

    u64 ticks = 0;
    if (units >= 0) {
        if (static_cast<u64>(units) > U64_MAX - epoch_ticks) return false;
        ticks = epoch_ticks + static_cast<u64>(units);
    } else {
        const u64 before = static_cast<u64>(-units);
        if (before > epoch_ticks) return false;
        ticks = epoch_ticks - before;
    }

    out->low  = static_cast<Dword>(ticks);
    out->high = static_cast<Dword>(ticks >> 32);
    return true;
}

[[nodiscard]] u64 file_time_ticks(File_Time time) noexcept {
    return (static_cast<u64>(time.high) << 32) | static_cast<u64>(time.low);
}

} // namespace

Monotonic_Time now_monotonic() noexcept {
    Large_Integer counter{};
    Large_Integer frequency{};
    if (QueryPerformanceCounter(&counter) == 0 || QueryPerformanceFrequency(&frequency) == 0) [[unlikely]] {
        NOSTD_PANIC("Monotonic clock failed!");
    }
    if (counter.value < 0 || frequency.value <= 0) [[unlikely]] {
        NOSTD_PANIC("Monotonic clock failed!");
    }

    const s64 nanoseconds = ticks_to_nanoseconds(
            static_cast<u64>(counter.value),
            static_cast<u64>(frequency.value));
    return Monotonic_Time{nanoseconds};
}

System_Time now_system() noexcept {
    File_Time file_time{};
    GetSystemTimePreciseAsFileTime(&file_time);
    return system_time_from_file_time(file_time_ticks(file_time));
}

bool try_local_calendar(System_Time time, Calendar_Time *calendar) noexcept {
    NOSTD_ASSERT(calendar != nullptr);

    File_Time file_time{};
    if (!write_file_time(time, &file_time)) return false;

    System_Fields utc_fields{};
    if (FileTimeToSystemTime(&file_time, &utc_fields) == 0) return false;

    System_Fields local_fields{};
    if (SystemTimeToTzSpecificLocalTime(nullptr, &utc_fields, &local_fields) == 0) return false;

    const Calendar_Time utc = to_utc_calendar(time);
    calendar->year          = local_fields.year;
    calendar->month         = static_cast<u8>(local_fields.month);
    calendar->day           = static_cast<u8>(local_fields.day);
    calendar->hour          = static_cast<u8>(local_fields.hour);
    calendar->minute        = static_cast<u8>(local_fields.minute);
    calendar->second        = static_cast<u8>(local_fields.second);
    calendar->nanosecond    = utc.nanosecond;
    calendar->weekday       = static_cast<u8>(local_fields.day_of_week);
    calendar->zone          = Time_Zone::LOCAL;
    return true;
}

bool try_from_local_calendar(const Calendar_Time &calendar, System_Time *time) noexcept {
    NOSTD_ASSERT(time != nullptr);

    System_Time ignored{};
    if (!try_from_utc_calendar(calendar, &ignored)) return false;
    if (calendar.year < 1601 || calendar.year > 30827) return false;

    System_Fields local{};
    local.year         = static_cast<u16>(calendar.year);
    local.month        = calendar.month;
    local.day          = calendar.day;
    local.hour         = calendar.hour;
    local.minute       = calendar.minute;
    local.second       = calendar.second;
    local.milliseconds = static_cast<u16>(calendar.nanosecond / 1000000u);

    System_Fields utc{};
    if (TzSpecificLocalTimeToSystemTime(nullptr, &local, &utc) == 0) return false;

    File_Time file_time{};
    if (SystemTimeToFileTime(&utc, &file_time) == 0) return false;

    s64 nanoseconds = 0;
    if (!detail::try_unix_nanoseconds_from_file_time(file_time_ticks(file_time), &nanoseconds)) return false;

    const s64 remainder = static_cast<s64>(calendar.nanosecond % 1000000u);
    if (!try_add(&nanoseconds, nanoseconds, remainder)) return false;
    time->nanoseconds = nanoseconds;
    return true;
}

} // namespace nostd
