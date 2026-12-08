#pragma once

#include <nostd/assert.hpp>
#include <nostd/bit.hpp>
#include <nostd/chars.hpp>
#include <nostd/meta.hpp>
#include <nostd/panic.hpp>
#include <nostd/string_view.hpp>
#include <nostd/types.hpp>

namespace nostd {

enum class Parse_Error : u8 {
    NONE,
    INVALID,
    OUT_OF_RANGE,
};

// `remainder` is the text after the value. Leading spaces are not skipped.
// OUT_OF_RANGE still consumes the number: integers saturate, floats become
// signed inf or signed zero.
template <typename T, Is_Character C>
struct Parse_Result {
    T value           = {};
    Basic_String_View<C> remainder;
    Parse_Error error = Parse_Error::NONE;
};

template <Is_Character C>
struct Parse_Token {
    Basic_String_View<C> value;
    bool found = false;
};

namespace detail {

constexpr usize PARSE_DIGIT_LIMIT = 800;

struct Parse_Decimal {
    u8 digit[PARSE_DIGIT_LIMIT] = {};
    u32 count                   = 0;
    s32 point                   = 0;
    bool negative               = false;
    bool truncated              = false;
};

template <Is_Character C>
[[nodiscard]] constexpr s32 parse_digit(C unit) noexcept {
    if (unit >= static_cast<C>('0') && unit <= static_cast<C>('9')) {
        return static_cast<s32>(static_cast<u32>(unit) - static_cast<u32>(static_cast<C>('0')));
    }
    if (unit >= static_cast<C>('a') && unit <= static_cast<C>('z')) {
        return static_cast<s32>(static_cast<u32>(unit) - static_cast<u32>(static_cast<C>('a'))) + 10;
    }
    if (unit >= static_cast<C>('A') && unit <= static_cast<C>('Z')) {
        return static_cast<s32>(static_cast<u32>(unit) - static_cast<u32>(static_cast<C>('A'))) + 10;
    }
    return -1;
}

template <Is_Character C>
[[nodiscard]] constexpr bool ascii_equals(C unit, char ascii) noexcept {
    return static_cast<u32>(unit) == static_cast<u32>(ascii);
}

template <Is_Character C>
[[nodiscard]] constexpr bool starts_with_word(
        Basic_String_View<C> text,
        const char *word,
        usize *consumed) noexcept {
    usize index = 0;
    while (word[index] != '\0') {
        if (index >= text.size) return false;
        const char expected = word[index] >= 'A' && word[index] <= 'Z' ? static_cast<char>(word[index] - 'A' + 'a') : word[index];
        C unit              = text.data[index];
        if (unit >= static_cast<C>('A') && unit <= static_cast<C>('Z')) {
            unit = static_cast<C>(unit - static_cast<C>('A') + static_cast<C>('a'));
        }
        if (!ascii_equals(unit, expected)) return false;
        index += 1;
    }
    if (index < text.size && is_alnum(text.data[index])) return false;
    *consumed = index;
    return true;
}

template <Is_Character C>
constexpr void trim_spaces(Basic_String_View<C> *text) noexcept {
    while (!is_empty(*text) && is_space(text->data[0])) {
        advance(text, 1);
    }
}

constexpr void strip_leading_zeros(Parse_Decimal *decimal) noexcept {
    u32 skip = 0;
    while (skip < decimal->count && decimal->digit[skip] == 0) {
        skip += 1;
    }
    if (skip == 0) return;
    for (u32 index = skip; index < decimal->count; index += 1) {
        decimal->digit[index - skip] = decimal->digit[index];
    }
    decimal->count -= skip;
    decimal->point -= static_cast<s32>(skip);
    if (decimal->count == 0) decimal->point = 0;
}

constexpr void strip_trailing_zeros(Parse_Decimal *decimal) noexcept {
    while (decimal->count > 0 && decimal->digit[decimal->count - 1] == 0) {
        decimal->count -= 1;
    }
    if (decimal->count == 0) decimal->point = 0;
}

// value = 0.digits * 10^point. Multiply by 2.
constexpr void multiply_decimal_by_two(Parse_Decimal *decimal) noexcept {
    if (decimal->count == 0) return;

    u32 carry = 0;
    for (u32 index = decimal->count; index > 0; index -= 1) {
        const u32 value           = static_cast<u32>(decimal->digit[index - 1]) * 2u + carry;
        decimal->digit[index - 1] = static_cast<u8>(value % 10u);
        carry                     = value / 10u;
    }
    if (carry == 0) {
        strip_trailing_zeros(decimal);
        return;
    }

    if (decimal->count == PARSE_DIGIT_LIMIT) {
        if (decimal->digit[PARSE_DIGIT_LIMIT - 1] != 0) decimal->truncated = true;
        for (u32 index = PARSE_DIGIT_LIMIT - 1; index > 0; index -= 1) {
            decimal->digit[index] = decimal->digit[index - 1];
        }
        decimal->digit[0] = static_cast<u8>(carry);
    } else {
        for (u32 index = decimal->count; index > 0; index -= 1) {
            decimal->digit[index] = decimal->digit[index - 1];
        }
        decimal->digit[0] = static_cast<u8>(carry);
        decimal->count += 1;
    }
    decimal->point += 1;
    strip_trailing_zeros(decimal);
}

// value = 0.digits * 10^point. Divide by 2.
constexpr void divide_decimal_by_two(Parse_Decimal *decimal) noexcept {
    if (decimal->count == 0) return;

    u32 remainder = 0;
    for (u32 index = 0; index < decimal->count; index += 1) {
        const u32 value       = remainder * 10u + decimal->digit[index];
        decimal->digit[index] = static_cast<u8>(value / 2u);
        remainder             = value % 2u;
    }
    while (remainder != 0 && decimal->count < PARSE_DIGIT_LIMIT) {
        const u32 value                = remainder * 10u;
        decimal->digit[decimal->count] = static_cast<u8>(value / 2u);
        decimal->count += 1;
        remainder = value % 2u;
    }
    if (remainder != 0) decimal->truncated = true;
    strip_leading_zeros(decimal);
    strip_trailing_zeros(decimal);
}

[[nodiscard]] constexpr u64 decimal_integer(const Parse_Decimal &decimal) noexcept {
    if (decimal.point <= 0 || decimal.count == 0) return 0;
    u64 value      = 0;
    const u32 stop = static_cast<u32>(decimal.point);
    for (u32 index = 0; index < stop && index < decimal.count; index += 1) {
        value = value * 10u + decimal.digit[index];
    }
    for (u32 index = decimal.count; index < stop && index < decimal.count + 20u; index += 1) {
        value *= 10u;
    }
    return value;
}

[[nodiscard]] constexpr bool decimal_should_round_up(const Parse_Decimal &decimal) noexcept {
    if (decimal.point < 0 || static_cast<u32>(decimal.point) >= decimal.count) return false;
    const u8 digit = decimal.digit[static_cast<u32>(decimal.point)];
    bool sticky    = decimal.truncated;
    for (u32 index = static_cast<u32>(decimal.point) + 1u; index < decimal.count; index += 1) {
        if (decimal.digit[index] != 0) sticky = true;
    }
    if (digit > 5) return true;
    if (digit < 5) return false;
    if (sticky) return true;
    if (decimal.point == 0) return false;
    return (decimal.digit[static_cast<u32>(decimal.point) - 1u] & 1u) != 0;
}

template <typename Float>
struct Float_Layout;

template <>
struct Float_Layout<f64> {
    static constexpr u32 stored_bits = 52;
    static constexpr s32 bias        = 1023;
    static constexpr u32 width_bits  = 53;
};

template <>
struct Float_Layout<f32> {
    static constexpr u32 stored_bits = 23;
    static constexpr s32 bias        = 127;
    static constexpr u32 width_bits  = 24;
};

inline constexpr f64 PARSE_POW10_F64[] = {
        1e0,  1e1,  1e2,  1e3,  1e4,  1e5,  1e6,  1e7,  1e8,  1e9,  1e10, 1e11,
        1e12, 1e13, 1e14, 1e15, 1e16, 1e17, 1e18, 1e19, 1e20, 1e21, 1e22,
};

inline constexpr f32 PARSE_POW10_F32[] = {
        1e0f, 1e1f, 1e2f, 1e3f, 1e4f, 1e5f, 1e6f, 1e7f, 1e8f, 1e9f, 1e10f,
};

[[nodiscard]] constexpr u64 significand_of(const Parse_Decimal &decimal, bool *fits) noexcept {
    u64 value = 0;
    *fits     = decimal.count <= 19;
    for (u32 index = 0; index < decimal.count; index += 1) {
        if (value > (U64_MAX - decimal.digit[index]) / 10u) {
            *fits = false;
            return 0;
        }
        value = value * 10u + decimal.digit[index];
    }
    return value;
}

// True when sig * 10^exp10 is a normal binary float with no rounding.
template <typename Float>
[[nodiscard]] constexpr bool float_is_exact(u64 significand, s32 power) noexcept {
    constexpr u32 width     = Float_Layout<Float>::width_bits;
    constexpr s32 max_power = sizeof(Float) == 8 ? 22 : 10;
    constexpr s32 max_exp   = Float_Layout<Float>::bias;
    constexpr s32 min_exp   = 1 - Float_Layout<Float>::bias;
    if (significand == 0) return true;
    if (power > max_power || power < -max_power) return false;
    if (significand > (u64{1} << width)) return false;

    const u32 zeros = count_trailing_zeros(significand);
    const u64 odd   = significand >> zeros;
    if (power >= 0) {
        u64 five = 1;
        for (s32 step = 0; step < power; step += 1) {
            five *= 5u;
        }
        if (odd > U64_MAX / five) return false;
        const u64 product = odd * five;
        const u32 bits    = 64u - count_leading_zeros(product);
        if (bits > width) return false;
        const s32 exponent = static_cast<s32>(zeros) + power + static_cast<s32>(bits) - 1;
        return exponent <= max_exp && exponent >= min_exp;
    }

    const u32 steps = static_cast<u32>(-power);
    u64 five        = 1;
    for (u32 step = 0; step < steps; step += 1) {
        five *= 5u;
    }
    if (significand % five != 0) return false;
    const u64 quotient = significand / five;
    if (quotient == 0) return false;
    const u32 qzeros = count_trailing_zeros(quotient);
    const u64 qodd   = quotient >> qzeros;
    const u32 bits   = 64u - count_leading_zeros(qodd);
    if (bits > width) return false;
    const s32 exponent = static_cast<s32>(qzeros) - static_cast<s32>(steps) + static_cast<s32>(bits) - 1;
    return exponent <= max_exp && exponent >= min_exp;
}

template <typename Float>
[[nodiscard]] constexpr Float float_from_exact(u64 significand, s32 power, bool negative) noexcept {
    Float magnitude = {};
    if (power >= 0) {
        if constexpr (sizeof(Float) == 8) {
            magnitude = static_cast<f64>(significand) * PARSE_POW10_F64[power];
        } else {
            magnitude = static_cast<f32>(significand) * PARSE_POW10_F32[power];
        }
    } else if constexpr (sizeof(Float) == 8) {
        magnitude = static_cast<f64>(significand) / PARSE_POW10_F64[-power];
    } else {
        magnitude = static_cast<f32>(significand) / PARSE_POW10_F32[-power];
    }
    return negative ? -magnitude : magnitude;
}

template <typename Float>
[[nodiscard]] constexpr Float float_from_bits(u64 mantissa, u32 exponent, bool negative) noexcept {
    constexpr u32 stored = Float_Layout<Float>::stored_bits;
    if constexpr (sizeof(Float) == 8) {
        u64 bits = mantissa & ((u64{1} << stored) - 1u);
        bits |= static_cast<u64>(exponent) << stored;
        if (negative) bits |= u64{1} << 63;
        return bit_cast<f64>(bits);
    } else {
        u32 bits = static_cast<u32>(mantissa) & ((1u << stored) - 1u);
        bits |= exponent << stored;
        if (negative) bits |= 1u << 31;
        return bit_cast<f32>(bits);
    }
}

template <typename Float>
[[nodiscard]] constexpr Float signed_zero(bool negative) noexcept {
    return negative ? -Float{0} : Float{0};
}

template <typename Float>
[[nodiscard]] constexpr Float signed_infinity(bool negative) noexcept {
    if constexpr (sizeof(Float) == 8) {
        return float_from_bits<f64>(0, 0x7FFu, negative);
    } else {
        return float_from_bits<f32>(0, 0xFFu, negative);
    }
}

enum class Decimal_Float_Kind : u8 {
    VALUE,
    OUT_OF_RANGE,
    TOO_SMALL,
};

template <typename Float>
struct Decimal_Float {
    Float value             = {};
    Decimal_Float_Kind kind = Decimal_Float_Kind::VALUE;
};

template <typename Float>
[[nodiscard]] constexpr auto convert_decimal(Parse_Decimal decimal) noexcept -> Decimal_Float<Float> {
    Decimal_Float<Float> result{};
    result.value = signed_zero<Float>(decimal.negative);
    if (decimal.count == 0) return result;

    if (decimal.point > 400) {
        result.value = signed_infinity<Float>(decimal.negative);
        result.kind  = Decimal_Float_Kind::OUT_OF_RANGE;
        return result;
    }
    if (decimal.point < -400) {
        result.kind = Decimal_Float_Kind::TOO_SMALL;
        return result;
    }

    bool fits           = false;
    const u64 digits    = significand_of(decimal, &fits);
    const s32 power     = decimal.point - static_cast<s32>(decimal.count);
    if (fits && !decimal.truncated && float_is_exact<Float>(digits, power)) {
        result.value = float_from_exact<Float>(digits, power, decimal.negative);
        return result;
    }

    constexpr u32 stored = Float_Layout<Float>::stored_bits;
    constexpr s32 bias   = Float_Layout<Float>::bias;
    constexpr s32 emin   = 1 - bias;

    s32 exponent = 0;
    u32 guard    = 0;
    while (decimal.count != 0 && (decimal.point > 1 || (decimal.point == 1 && decimal.digit[0] >= 2))) {
        divide_decimal_by_two(&decimal);
        exponent += 1;
        guard += 1;
        if (guard > 20000u) break;
    }
    while (decimal.count != 0 && decimal.point <= 0) {
        multiply_decimal_by_two(&decimal);
        exponent -= 1;
        guard += 1;
        if (guard > 40000u) break;
    }

    bool denormal = false;
    if (exponent > bias) {
        result.value = signed_infinity<Float>(decimal.negative);
        result.kind  = Decimal_Float_Kind::OUT_OF_RANGE;
        return result;
    }
    if (exponent < emin) {
        const u32 shift = static_cast<u32>(emin - exponent);
        if (shift > stored + 2u) {
            result.kind = Decimal_Float_Kind::TOO_SMALL;
            return result;
        }
        for (u32 step = 0; step < shift; step += 1) {
            divide_decimal_by_two(&decimal);
        }
        exponent = emin;
        denormal = true;
    }

    for (u32 step = 0; step < stored; step += 1) {
        multiply_decimal_by_two(&decimal);
    }

    u64 significand = decimal_integer(decimal);
    if (decimal_should_round_up(decimal)) significand += 1;

    u32 stored_exponent = 0;
    u64 stored_mantissa = 0;
    if (!denormal) {
        if (significand >= (u64{1} << (stored + 1u))) {
            significand >>= 1;
            exponent += 1;
        }
        if (exponent > bias) {
            result.value = signed_infinity<Float>(decimal.negative);
            result.kind  = Decimal_Float_Kind::OUT_OF_RANGE;
            return result;
        }
        stored_exponent = static_cast<u32>(exponent + bias);
        stored_mantissa = significand - (u64{1} << stored);
    } else if (significand >= (u64{1} << stored)) {
        stored_exponent = 1;
        stored_mantissa = 0;
    } else if (significand == 0) {
        result.kind = Decimal_Float_Kind::TOO_SMALL;
        return result;
    } else {
        stored_mantissa = significand;
    }

    result.value = float_from_bits<Float>(stored_mantissa, stored_exponent, decimal.negative);
    return result;
}

template <Is_Character C>
constexpr void push_digit(Parse_Decimal *decimal, u8 digit, bool fraction) noexcept {
    if (!fraction) {
        if (decimal->count == 0 && digit == 0) return;
        if (decimal->count < PARSE_DIGIT_LIMIT) decimal->digit[decimal->count] = digit;
        else if (digit != 0) decimal->truncated = true;
        decimal->count += decimal->count < PARSE_DIGIT_LIMIT ? 1u : 0u;
        decimal->point += 1;
        return;
    }

    if (decimal->count == 0 && digit == 0) {
        decimal->point -= 1;
        return;
    }
    if (decimal->count < PARSE_DIGIT_LIMIT) {
        decimal->digit[decimal->count] = digit;
        decimal->count += 1;
    } else if (digit != 0) {
        decimal->truncated = true;
    }
}

template <Is_Integer T, Is_Character C>
[[nodiscard]] constexpr auto parse_integer_text(Basic_String_View<C> text, u32 base) noexcept -> Parse_Result<T, C> {
    Parse_Result<T, C> result{};
    result.remainder = text;
    NOSTD_ASSERT(base >= 2 && base <= 36, "Integer base (%) is outside 2..36!", base);
    if (base < 2 || base > 36) {
        result.error = Parse_Error::INVALID;
        return result;
    }
    if (is_empty(text)) {
        result.error = Parse_Error::INVALID;
        return result;
    }

    bool negative = false;
    usize index   = 0;
    if (ascii_equals(text.data[0], '+') || ascii_equals(text.data[0], '-')) {
        negative = ascii_equals(text.data[0], '-');
        index    = 1;
    }
    if constexpr (Is_Unsigned_Integer<T>) {
        if (negative) {
            result.error = Parse_Error::INVALID;
            return result;
        }
    }
    if (index >= text.size || parse_digit(text.data[index]) < 0 ||
        static_cast<u32>(parse_digit(text.data[index])) >= base) {
        result.error = Parse_Error::INVALID;
        return result;
    }

    u64 limit = 0;
    if constexpr (Is_Unsigned_Integer<T>) {
        limit = static_cast<u64>(static_cast<T>(~T{0}));
    } else if (negative) {
        if constexpr (sizeof(T) == 1)      limit = 128ull;
        else if constexpr (sizeof(T) == 2) limit = 32768ull;
        else if constexpr (sizeof(T) == 4) limit = 2147483648ull;
        else                               limit = 9223372036854775808ull;
    } else if constexpr (sizeof(T) == 1) {
        limit = 127ull;
    } else if constexpr (sizeof(T) == 2) {
        limit = 32767ull;
    } else if constexpr (sizeof(T) == 4) {
        limit = 2147483647ull;
    } else {
        limit = 9223372036854775807ull;
    }

    u64 magnitude = 0;
    bool overflow = false;
    bool saw_digit = false;
    for (; index < text.size; index += 1) {
        const s32 digit = parse_digit(text.data[index]);
        if (digit < 0 || static_cast<u32>(digit) >= base) break;
        saw_digit = true;
        if (overflow) continue;
        const u64 base_value = base;
        if (magnitude > limit / base_value ||
            (magnitude == limit / base_value && static_cast<u64>(digit) > limit % base_value)) {
            overflow = true;
            continue;
        }
        magnitude = magnitude * base_value + static_cast<u64>(digit);
    }
    if (!saw_digit) {
        result.error = Parse_Error::INVALID;
        return result;
    }

    result.remainder = slice(text, index);
    if (overflow) {
        result.error = Parse_Error::OUT_OF_RANGE;
        if constexpr (Is_Unsigned_Integer<T>) {
            result.value = static_cast<T>(~T{0});
        } else if (negative) {
            if constexpr (sizeof(T) == 1)      result.value = static_cast<T>(S8_MIN);
            else if constexpr (sizeof(T) == 2) result.value = static_cast<T>(S16_MIN);
            else if constexpr (sizeof(T) == 4) result.value = static_cast<T>(S32_MIN);
            else                               result.value = static_cast<T>(S64_MIN);
        } else if constexpr (sizeof(T) == 1) {
            result.value = static_cast<T>(S8_MAX);
        } else if constexpr (sizeof(T) == 2) {
            result.value = static_cast<T>(S16_MAX);
        } else if constexpr (sizeof(T) == 4) {
            result.value = static_cast<T>(S32_MAX);
        } else {
            result.value = static_cast<T>(S64_MAX);
        }
        return result;
    }

    if (negative) {
        if constexpr (sizeof(T) == 8) {
            if (magnitude == 9223372036854775808ull) result.value = static_cast<T>(S64_MIN);
            else                                     result.value = static_cast<T>(-static_cast<s64>(magnitude));
        } else {
            result.value = static_cast<T>(-static_cast<s64>(magnitude));
        }
    } else {
        result.value = static_cast<T>(magnitude);
    }
    return result;
}

template <Is_Floating Float, Is_Character C>
[[nodiscard]] constexpr auto parse_float_text(Basic_String_View<C> text) noexcept -> Parse_Result<Float, C> {
    Parse_Result<Float, C> result{};
    result.remainder = text;
    if (is_empty(text)) {
        result.error = Parse_Error::INVALID;
        return result;
    }

    bool negative = false;
    usize index   = 0;
    if (ascii_equals(text.data[0], '+') || ascii_equals(text.data[0], '-')) {
        negative = ascii_equals(text.data[0], '-');
        index    = 1;
    }
    if (index >= text.size) {
        result.error = Parse_Error::INVALID;
        return result;
    }

    const Basic_String_View<C> rest = slice(text, index);
    usize special                   = 0;
    if (starts_with_word(rest, "infinity", &special) || starts_with_word(rest, "inf", &special)) {
        result.value     = signed_infinity<Float>(negative);
        result.remainder = slice(text, index + special);
        return result;
    }
    if (starts_with_word(rest, "nan", &special)) {
        if constexpr (sizeof(Float) == 8) {
            result.value = float_from_bits<f64>(1ull << 51, 0x7FFu, negative);
        } else {
            result.value = float_from_bits<f32>(1u << 22, 0xFFu, negative);
        }
        result.remainder = slice(text, index + special);
        return result;
    }

    Parse_Decimal decimal{};
    decimal.negative = negative;
    bool saw_digit   = false;
    bool saw_point   = false;
    for (; index < text.size; index += 1) {
        if (!saw_point && ascii_equals(text.data[index], '.')) {
            saw_point = true;
            continue;
        }
        const s32 digit = parse_digit(text.data[index]);
        if (digit < 0 || digit > 9) break;
        saw_digit = true;
        push_digit<C>(&decimal, static_cast<u8>(digit), saw_point);
    }
    if (!saw_digit) {
        result.error = Parse_Error::INVALID;
        return result;
    }

    if (index < text.size && (ascii_equals(text.data[index], 'e') || ascii_equals(text.data[index], 'E'))) {
        usize exponent_index = index + 1;
        bool exponent_negative = false;
        if (exponent_index < text.size &&
            (ascii_equals(text.data[exponent_index], '+') || ascii_equals(text.data[exponent_index], '-'))) {
            exponent_negative = ascii_equals(text.data[exponent_index], '-');
            exponent_index += 1;
        }
        if (exponent_index < text.size && parse_digit(text.data[exponent_index]) >= 0 &&
            parse_digit(text.data[exponent_index]) <= 9) {
            s32 exponent = 0;
            bool saturated = false;
            for (; exponent_index < text.size; exponent_index += 1) {
                const s32 digit = parse_digit(text.data[exponent_index]);
                if (digit < 0 || digit > 9) break;
                if (saturated) continue;
                if (exponent > (1000000 - digit) / 10) {
                    exponent = 1000000;
                    saturated = true;
                    continue;
                }
                exponent = exponent * 10 + digit;
            }
            if (exponent_negative) {
                if (decimal.point < -1000000 + exponent) decimal.point = -1000000;
                else                                     decimal.point -= exponent;
            } else if (decimal.point > 1000000 - exponent) {
                decimal.point = 1000000;
            } else {
                decimal.point += exponent;
            }
            index = exponent_index;
        }
    }

    strip_trailing_zeros(&decimal);
    result.remainder = slice(text, index);
    const Decimal_Float<Float> converted = convert_decimal<Float>(decimal);
    result.value                         = converted.value;
    if (converted.kind != Decimal_Float_Kind::VALUE) result.error = Parse_Error::OUT_OF_RANGE;
    return result;
}

} // namespace detail

template <Is_Integer T, Is_Character C>
[[nodiscard]] constexpr auto parse_integer(Basic_String_View<C> text, u32 base = 10) noexcept -> Parse_Result<T, C> {
    return detail::parse_integer_text<T>(text, base);
}

template <Is_Floating T, Is_Character C>
[[nodiscard]] constexpr auto parse_float(Basic_String_View<C> text) noexcept -> Parse_Result<T, C> {
    return detail::parse_float_text<T>(text);
}

template <Is_Character C>
[[nodiscard]] constexpr auto parse_bool(Basic_String_View<C> text) noexcept -> Parse_Result<bool, C> {
    Parse_Result<bool, C> result{};
    result.remainder = text;
    usize consumed   = 0;
    if (detail::starts_with_word(text, "true", &consumed)) {
        result.value     = true;
        result.remainder = slice(text, consumed);
        return result;
    }
    if (detail::starts_with_word(text, "false", &consumed)) {
        result.value     = false;
        result.remainder = slice(text, consumed);
        return result;
    }
    result.error = Parse_Error::INVALID;
    return result;
}

template <Is_Character C>
[[nodiscard]] constexpr auto parse_token(
        Basic_String_View<C> *line,
        Identity<Basic_String_View<C>> delimiters) noexcept -> Parse_Token<C> {
    NOSTD_ASSERT(line != nullptr);
    NOSTD_ASSERT(delimiters.data != nullptr || delimiters.size == 0);

    Basic_String_View<C> cursor = *line;
    detail::trim_spaces(&cursor);
    Parse_Token<C> token{};
    if (is_empty(cursor)) return token;

    const bool delimited = !is_empty(delimiters) && contains(delimiters, cursor.data[0]);
    usize end            = 0;
    if (delimited) {
        end = 1;
    } else {
        while (end < cursor.size && !is_space(cursor.data[end]) && !contains(delimiters, cursor.data[end])) {
            end += 1;
        }
    }
    token.value = slice(cursor, 0, end);
    token.found = true;
    *line       = slice(cursor, end);
    return token;
}

template <Is_Integer T, Is_Character C>
[[nodiscard]] constexpr Parse_Error parse_integer(Basic_String_View<C> *line, T *value, u32 base = 10) noexcept {
    NOSTD_ASSERT(line != nullptr);
    NOSTD_ASSERT(value != nullptr);

    Basic_String_View<C> cursor = *line;
    detail::trim_spaces(&cursor);
    const Parse_Result<T, C> parsed = parse_integer<T>(cursor, base);
    if (parsed.error == Parse_Error::INVALID) return Parse_Error::INVALID;
    *value = parsed.value;
    *line  = parsed.remainder;
    return parsed.error;
}

template <Is_Floating T, Is_Character C>
[[nodiscard]] constexpr Parse_Error parse_float(Basic_String_View<C> *line, T *value) noexcept {
    NOSTD_ASSERT(line != nullptr);
    NOSTD_ASSERT(value != nullptr);

    Basic_String_View<C> cursor = *line;
    detail::trim_spaces(&cursor);
    const Parse_Result<T, C> parsed = parse_float<T>(cursor);
    if (parsed.error == Parse_Error::INVALID) return Parse_Error::INVALID;
    *value = parsed.value;
    *line  = parsed.remainder;
    return parsed.error;
}

template <Is_Character C>
[[nodiscard]] constexpr Parse_Error parse_bool(Basic_String_View<C> *line, bool *value) noexcept {
    NOSTD_ASSERT(line != nullptr);
    NOSTD_ASSERT(value != nullptr);

    Basic_String_View<C> cursor = *line;
    detail::trim_spaces(&cursor);
    const Parse_Result<bool, C> parsed = parse_bool(cursor);
    if (parsed.error == Parse_Error::INVALID) return Parse_Error::INVALID;
    *value = parsed.value;
    *line  = parsed.remainder;
    return parsed.error;
}

} // namespace nostd
