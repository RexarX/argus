#pragma once

#include <nostd/assert.hpp>
#include <nostd/bit.hpp>
#include <nostd/types.hpp>

namespace nostd {

// Finite value = +/- coefficient * 10^(exponent - count + 1).
// `digit` is that coefficient, most significant digit first, with no leading zero.
// `digits` is the same coefficient when it fits in u64 (`count` <= 18). A longer
// exact integer leaves `digits` at 0 and keeps the digits in `digit`.
// Zero is `count` == 0 and `digits` == 0. nan leaves negative false. inf keeps
// its sign, including -0 on a zero result.
struct Float_Decimal {
    u64 digits    = 0;
    u8 digit[24]  = {};
    s32 exponent  = 0;
    u32 count     = 0;
    bool negative = false;
    bool infinite = false;
    bool nan      = false;
};

// whole and digits are the integer and fractional parts of a finite value
// below 2^64. digits has exactly `precision` places, including leading zeros.
struct Fixed_Digits {
    u64 whole  = 0;
    u64 digits = 0;
};

[[nodiscard]] constexpr Float_Decimal float_to_decimal(f64 value) noexcept;
[[nodiscard]] constexpr Float_Decimal float_to_decimal(f32 value) noexcept;
[[nodiscard]] constexpr Float_Decimal float_to_decimal(f64 value, u8 significant_digits) noexcept;
[[nodiscard]] constexpr Float_Decimal float_to_decimal(f32 value, u8 significant_digits) noexcept;
[[nodiscard]] constexpr Fixed_Digits fixed_digits(f64 value, u8 precision) noexcept;

namespace detail {

constexpr u32 WIDE_LIMBS              = 16;
constexpr u32 FLOAT64_SHORTEST_DIGITS = 17;
constexpr u32 FLOAT32_SHORTEST_DIGITS = 9;
constexpr u8 SIGNIFICANT_DIGIT_LIMIT  = 18;
constexpr u32 DECIMAL_DIGIT_CAPACITY  = sizeof(Float_Decimal::digit);

struct Wide {
    u64 limb[WIDE_LIMBS] = {};
    u32 size             = 0;
};

[[nodiscard]] constexpr bool u128_bit(U128 value, s32 index) noexcept {
    if (index < 0 || index >= 128) return false;
    if (index < 64)                return ((value.low >> static_cast<u32>(index)) & 1ull) != 0;
    return ((value.high >> static_cast<u32>(index - 64)) & 1ull) != 0;
}

[[nodiscard]] constexpr bool u128_any_below(U128 value, s32 index) noexcept {
    if (index <= 0)   return false;
    if (index >= 128) return value.low != 0 || value.high != 0;
    if (index < 64) {
        const u64 mask = (u64{1} << static_cast<u32>(index)) - 1;
        return (value.low & mask) != 0;
    }
    if (index == 64) return value.low != 0;
    if (value.low != 0) return true;
    const u64 mask = (u64{1} << static_cast<u32>(index - 64)) - 1;
    return (value.high & mask) != 0;
}

[[nodiscard]] constexpr U128 u128_shift_right(U128 value, s32 shift) noexcept {
    U128 result;
    if (shift <= 0)   return value;
    if (shift >= 128) return result;
    if (shift >= 64) {
        result.low = value.high >> static_cast<u32>(shift - 64);
        return result;
    }
    result.low  = (value.low >> static_cast<u32>(shift)) | (value.high << static_cast<u32>(64 - shift));
    result.high = value.high >> static_cast<u32>(shift);
    return result;
}

// Ties round to even. shift >= 128 yields 0. The quotient fits in u64 for the
// fractional scales used by fixed_digits.
[[nodiscard]] constexpr u64 shift_right_round_even(U128 value, s32 shift) noexcept {
    if (shift <= 0)   return value.low;
    if (shift >= 128) return 0;
    const U128 quotient = u128_shift_right(value, shift);
    const bool half     = u128_bit(value, shift - 1);
    const bool sticky   = u128_any_below(value, shift - 1);
    u64 digits          = quotient.low;
    if (half && (sticky || (digits & 1ull) != 0)) digits += 1;
    return digits;
}

[[nodiscard]] constexpr u64 pow10_u64(u8 precision) noexcept {
    u64 scale = 1;
    for (u8 index = 0; index < precision; index += 1) {
        scale *= 10;
    }
    return scale;
}

constexpr void decompose_finite(f64 value, u64 *significand, s32 *power) noexcept {
    const u64 bits     = bit_cast<u64>(value);
    const u64 exponent = (bits >> 52) & 0x7FFull;
    const u64 fraction = bits & 0x000FFFFFFFFFFFFFull;
    if (exponent == 0) {
        *significand = fraction;
        *power       = -1074;
        return;
    }
    *significand = fraction | (u64{1} << 52);
    *power       = static_cast<s32>(exponent) - 1023 - 52;
}

constexpr void wide_trim(Wide *value) noexcept {
    while (value->size > 0 && value->limb[value->size - 1] == 0) {
        value->size -= 1;
    }
}

constexpr void wide_set(Wide *value, u64 bits) noexcept {
    value->limb[0] = bits;
    for (u32 index = 1; index < WIDE_LIMBS; index += 1) {
        value->limb[index] = 0;
    }
    value->size = bits == 0 ? 0 : 1;
}

[[nodiscard]] constexpr bool wide_is_zero(const Wide &value) noexcept {
    return value.size == 0;
}

[[nodiscard]] constexpr s32 wide_compare(const Wide &left, const Wide &right) noexcept {
    const u32 count = left.size > right.size ? left.size : right.size;
    for (u32 index = count; index > 0; index -= 1) {
        const u64 lhs = index <= left.size ? left.limb[index - 1] : 0;
        const u64 rhs = index <= right.size ? right.limb[index - 1] : 0;
        if (lhs < rhs) return -1;
        if (lhs > rhs) return 1;
    }
    return 0;
}

constexpr void wide_mul_u64(Wide *value, u64 factor) noexcept {
    if (factor == 0 || value->size == 0) {
        wide_set(value, 0);
        return;
    }
    if (factor == 1) return;

    u64 carry = 0;
    for (u32 index = 0; index < value->size; index += 1) {
        const U128 product = mul64(value->limb[index], factor);
        const u64 low      = product.low + carry;
        const u64 high     = product.high + (low < product.low ? 1 : 0);
        value->limb[index] = low;
        carry              = high;
    }
    if (carry != 0) {
        NOSTD_ASSERT(value->size < WIDE_LIMBS);
        value->limb[value->size] = carry;
        value->size += 1;
    }
}

constexpr void wide_shl(Wide *value, s32 shift) noexcept {
    if (shift <= 0 || value->size == 0) return;
    const u32 limbs = static_cast<u32>(shift / 64);
    const u32 bits  = static_cast<u32>(shift % 64);
    NOSTD_ASSERT(value->size + limbs + (bits != 0 ? 1 : 0) <= WIDE_LIMBS);

    if (limbs > 0) {
        for (u32 index = value->size; index > 0; index -= 1) {
            value->limb[index - 1 + limbs] = value->limb[index - 1];
        }
        for (u32 index = 0; index < limbs; index += 1) {
            value->limb[index] = 0;
        }
        value->size += limbs;
    }
    if (bits == 0) {
        wide_trim(value);
        return;
    }

    u64 carry = 0;
    for (u32 index = 0; index < value->size; index += 1) {
        const u64 next     = value->limb[index] >> (64 - bits);
        value->limb[index] = (value->limb[index] << bits) | carry;
        carry              = next;
    }
    if (carry != 0) {
        NOSTD_ASSERT(value->size < WIDE_LIMBS);
        value->limb[value->size] = carry;
        value->size += 1;
    }
}

constexpr void wide_add(Wide *left, const Wide &right) noexcept {
    const u32 count = left->size > right.size ? left->size : right.size;
    u64 carry       = 0;
    for (u32 index = 0; index < count; index += 1) {
        const u64 lhs        = index < left->size ? left->limb[index] : 0;
        const u64 rhs        = index < right.size ? right.limb[index] : 0;
        const u64 sum        = lhs + rhs;
        const u64 with_carry = sum + carry;
        carry                = (sum < lhs || with_carry < sum) ? 1 : 0;
        left->limb[index]    = with_carry;
    }
    left->size = count;
    if (carry != 0) {
        NOSTD_ASSERT(left->size < WIDE_LIMBS);
        left->limb[left->size] = carry;
        left->size += 1;
    }
    wide_trim(left);
}

constexpr void wide_sub(Wide *left, const Wide &right) noexcept {
    NOSTD_ASSERT(wide_compare(*left, right) >= 0);

    u64 borrow = 0;
    for (u32 index = 0; index < left->size; index += 1) {
        const u64 rhs       = index < right.size ? right.limb[index] : 0;
        const u64 cur       = left->limb[index];
        left->limb[index]   = cur - rhs - borrow;
        borrow              = (cur < rhs || (borrow != 0 && cur == rhs)) ? 1 : 0;
    }
    NOSTD_ASSERT(borrow == 0);
    wide_trim(left);
}

// Quotient of numer / denom. The caller keeps the quotient below 10.
[[nodiscard]] constexpr u32 wide_divmod_small(const Wide &numer, const Wide &denom, Wide *rem) noexcept {
    NOSTD_ASSERT(!wide_is_zero(denom));
    if (wide_compare(numer, denom) < 0) {
        *rem = numer;
        wide_trim(rem);
        return 0;
    }

    Wide prod;
    wide_set(&prod, 0);
    u32 quotient = 0;
    while (true) {
        Wide next = prod;
        wide_add(&next, denom);
        if (wide_compare(next, numer) > 0) break;
        prod = next;
        quotient += 1;
        NOSTD_ASSERT(quotient <= 10);
    }
    *rem = numer;
    wide_sub(rem, prod);
    return quotient;
}

[[nodiscard]] constexpr s32 wide_compare_twice(const Wide &left, const Wide &right) noexcept {
    Wide twice = left;
    wide_shl(&twice, 1);
    return wide_compare(twice, right);
}

constexpr void wide_set_scaled(Wide *value, u64 coef, s32 five, s32 two) noexcept {
    NOSTD_ASSERT(five >= 0);
    NOSTD_ASSERT(two >= 0);

    wide_set(value, coef);
    for (s32 index = 0; index < five; index += 1) {
        wide_mul_u64(value, 5);
    }
    if (two > 0) wide_shl(value, two);
}

// floor(log10(significand * 2^power)), low by at most one for positive results.
[[nodiscard]] constexpr s32 estimate_log10(u64 significand, s32 power) noexcept {
    s32 binary = power;
    u64 normal = significand;
    while (normal != 0 && normal < (u64{1} << 52)) {
        normal <<= 1;
        binary -= 1;
    }
    const s32 log_two = binary + 52;
    s32 exponent      = static_cast<s32>((static_cast<s64>(log_two) * 315653) >> 20);
    if (exponent > 0) exponent -= 1;
    return exponent;
}

constexpr void scale_decimal(
        u64 significand,
        s32 power,
        bool lower_closer,
        bool with_margin,
        s32 exponent,
        Wide *numer,
        Wide *denom,
        Wide *low,
        Wide *high) noexcept {
    const s32 five_num = exponent < 0 ? -exponent : 0;
    const s32 five_den = exponent > 0 ? exponent : 0;
    const s32 two_v    = power - exponent;
    s32 two_den        = two_v < 0 ? -two_v : 0;
    s32 two_h          = 0;
    s32 two_l          = 0;
    if (with_margin) {
        two_h = power - 1 - exponent;
        two_l = power - (lower_closer ? 2 : 1) - exponent;
        const s32 neg_h = two_h < 0 ? -two_h : 0;
        const s32 neg_l = two_l < 0 ? -two_l : 0;
        if (neg_h > two_den) two_den = neg_h;
        if (neg_l > two_den) two_den = neg_l;
    }

    wide_set_scaled(numer, significand, five_num, two_v + two_den);
    wide_set_scaled(denom, 1, five_den, two_den);
    if (with_margin) {
        wide_set_scaled(high, 1, five_num, two_h + two_den);
        wide_set_scaled(low, 1, five_num, two_l + two_den);
    }
}

constexpr void normalize_decimal(
        Wide *numer,
        Wide *denom,
        Wide *low,
        Wide *high,
        bool with_margin,
        s32 *exponent) noexcept {
    bool in_range = false;
    for (u32 fix = 0; fix < 12; fix += 1) {
        if (wide_compare(*numer, *denom) < 0) {
            wide_mul_u64(numer, 10);
            if (with_margin) {
                wide_mul_u64(low, 10);
                wide_mul_u64(high, 10);
            }
            *exponent -= 1;
            continue;
        }
        Wide ten = *denom;
        wide_mul_u64(&ten, 10);
        if (wide_compare(*numer, ten) >= 0) {
            *denom = ten;
            *exponent += 1;
            continue;
        }
        in_range = true;
        break;
    }
    NOSTD_ASSERT(in_range);
}

constexpr void carry_decimal_digit(u8 *text, u32 count, s32 *exponent) noexcept {
    s32 index = static_cast<s32>(count) - 1;
    while (index >= 0 && text[index] == 9) {
        text[index] = 0;
        index -= 1;
    }
    if (index >= 0) {
        text[index] = static_cast<u8>(text[index] + 1);
        return;
    }
    text[0] = 1;
    *exponent += 1;
}

constexpr void strip_trailing_zeros(u32 *count, const u8 *text) noexcept {
    while (*count > 1 && text[*count - 1] == 0) {
        *count -= 1;
    }
}

[[nodiscard]] constexpr u64 pack_digits(const u8 *text, u32 count) noexcept {
    u64 packed = 0;
    for (u32 index = 0; index < count; index += 1) {
        packed = packed * 10 + text[index];
    }
    return packed;
}

// Exponent width used to choose fixed versus scientific text. The printer does
// not zero-pad, but the choice matches to_chars, which reserves two places.
[[nodiscard]] constexpr u32 shortest_exponent_width(s32 exponent) noexcept {
    u32 magnitude = exponent < 0 ? static_cast<u32>(-exponent) : static_cast<u32>(exponent);
    u32 width     = 1;
    while (magnitude >= 10) {
        magnitude /= 10;
        width += 1;
    }
    if (width < 2) width = 2;
    return width;
}

[[nodiscard]] constexpr u32 shortest_fixed_length(s32 exponent, u32 count) noexcept {
    if (exponent >= 0) {
        const u32 whole = static_cast<u32>(exponent) + 1;
        if (whole >= count) return whole;
        return count + 1;
    }
    return count + static_cast<u32>(-exponent) + 1;
}

[[nodiscard]] constexpr u32 shortest_scientific_length(s32 exponent, u32 count) noexcept {
    const u32 mantissa = count == 1 ? 1 : count + 1;
    return mantissa + 2 + shortest_exponent_width(exponent);
}

[[nodiscard]] constexpr u32 shortest_printed_length(s32 exponent, u32 count) noexcept {
    const u32 fixed      = shortest_fixed_length(exponent, count);
    const u32 scientific = shortest_scientific_length(exponent, count);
    return fixed < scientific ? fixed : scientific;
}

// Round-trip candidates. Smaller printed length wins. An exact decimal then
// beats a rounding of the same length. Otherwise the longer digit string wins:
// it is the closer expansion once trailing zeros are accounted for.
struct Decimal_Candidate {
    u8 digit[DECIMAL_DIGIT_CAPACITY] = {};
    u32 count                        = 0;
    s32 exponent                     = 0;
    u32 length                       = 0;
    bool found                       = false;
    bool exact                       = false;
};

constexpr void consider_text(
        Decimal_Candidate *best,
        const u8 *text,
        u32 count,
        s32 exponent,
        bool exact,
        bool allow_equal_length) noexcept {
    NOSTD_ASSERT(best != nullptr);
    if (count == 0 || count > DECIMAL_DIGIT_CAPACITY) return;
    const u32 length = shortest_printed_length(exponent, count);
    if (best->found) {
        if (length > best->length) return;
        if (length == best->length) {
            if (!allow_equal_length) return;
            if (!exact && best->exact)                        return;
            if (exact == best->exact && count <= best->count) return;
        }
    }

    best->found    = true;
    best->exact    = exact;
    best->length   = length;
    best->count    = count;
    best->exponent = exponent;
    for (u32 index = 0; index < count; index += 1) {
        best->digit[index] = text[index];
    }
}

constexpr void consider_rounded(
        Decimal_Candidate *best,
        const u8 *prefix,
        u32 prefix_count,
        u32 digit,
        bool round_up,
        s32 exponent,
        bool exact,
        bool allow_equal_length) noexcept {
    NOSTD_ASSERT(prefix_count < DECIMAL_DIGIT_CAPACITY);

    u8 text[DECIMAL_DIGIT_CAPACITY] = {};
    for (u32 index = 0; index < prefix_count; index += 1) {
        text[index] = prefix[index];
    }
    text[prefix_count] = static_cast<u8>(digit);
    u32 count          = prefix_count + 1;
    if (round_up) carry_decimal_digit(text, count, &exponent);
    strip_trailing_zeros(&count, text);
    consider_text(best, text, count, exponent, exact, allow_equal_length);
}

struct U128_Div {
    u64 hi  = 0;
    u64 lo  = 0;
    u32 rem = 0;
};

// Shift amounts are masked so every arm is defined. MSVC's constexpr evaluator
// rejects a shift that could be 64 or more, including in a branch it does not take.
[[nodiscard]] constexpr u64 shl_u64(u64 value, u32 shift) noexcept {
    if (shift >= 64) return 0;
    return value << (shift & 63u);
}

[[nodiscard]] constexpr u64 shr_u64(u64 value, u32 shift) noexcept {
    if (shift >= 64) return 0;
    return value >> (shift & 63u);
}

[[nodiscard]] constexpr U128_Div div_u128_small(u64 hi, u64 lo, u32 divisor) noexcept {
    u32 part[4] = {};
    part[0]     = static_cast<u32>(lo);
    part[1]     = static_cast<u32>(shr_u64(lo, 32));
    part[2]     = static_cast<u32>(hi);
    part[3]     = static_cast<u32>(shr_u64(hi, 32));
    u32 remainder = 0;
    u32 index     = 4;
    while (index > 0) {
        index -= 1;
        const u64 cur = (static_cast<u64>(remainder) << 32) | part[index];
        part[index]   = static_cast<u32>(cur / divisor);
        remainder     = static_cast<u32>(cur % divisor);
    }

    return {
        .hi  = static_cast<u64>(part[2]) | shl_u64(part[3], 32),
        .lo  = static_cast<u64>(part[0]) | shl_u64(part[1], 32),
        .rem = remainder,
    };
}

// Exact integers up to 2^128. Longer powers of two lose to scientific text.
constexpr void consider_exact_integer(Decimal_Candidate *best, u64 significand, s32 power) noexcept {
    u64 hi = 0;
    u64 lo = 0;
    if (power >= 0) {
        u32 bits = 0;
        u64 scan = significand;
        while (scan != 0) {
            scan = shr_u64(scan, 1);
            bits += 1;
        }
        if (bits == 0 || bits + static_cast<u32>(power) > 128) return;
        if (power >= 64) {
            lo = 0;
            hi = shl_u64(significand, static_cast<u32>(power - 64));
        } else if (power == 0) {
            hi = 0;
            lo = significand;
        } else {
            lo = shl_u64(significand, static_cast<u32>(power));
            hi = shr_u64(significand, static_cast<u32>(64 - power));
        }
    } else {
        const s32 shift = -power;
        if (shift <= 0 || shift >= 64) return;
        const u32 amount = static_cast<u32>(shift);
        const u64 mask   = shl_u64(1, amount) - 1;
        if ((significand & mask) != 0) return;
        hi = 0;
        lo = shr_u64(significand, amount);
    }
    if (hi == 0 && lo == 0) return;

    u8 reverse[40] = {};
    u32 raw        = 0;
    for (u32 step = 0; step < 40 && (hi != 0 || lo != 0); step += 1) {
        const U128_Div next = div_u128_small(hi, lo, 10);
        reverse[raw]        = static_cast<u8>(next.rem);
        hi                  = next.hi;
        lo                  = next.lo;
        raw += 1;
    }
    if (raw == 0) return;

    u32 first = 0;
    while (first + 1 < raw && reverse[first] == 0) {
        first += 1;
    }
    const u32 count = raw - first;
    if (count > DECIMAL_DIGIT_CAPACITY) return;

    u8 text[DECIMAL_DIGIT_CAPACITY] = {};
    for (u32 index = 0; index < count; index += 1) {
        text[index] = reverse[raw - 1 - index];
    }
    consider_text(best, text, count, static_cast<s32>(raw) - 1, true, true);
}

constexpr void store_decimal(Float_Decimal *result, const u8 *text, u32 count, s32 exponent, bool negative) noexcept {
    result->exponent = exponent;
    result->count    = count;
    result->negative = negative;
    for (u32 index = 0; index < count; index += 1) {
        result->digit[index] = text[index];
    }
    if (count <= SIGNIFICANT_DIGIT_LIMIT) result->digits = pack_digits(text, count);
}

// One left-to-right digit pass. A fixed count rounds the last digit, ties to even.
// Shortest keeps every in-range length and then the exact integer when it fits
// in 128 bits. Fewest characters win; an exact value beats a same-length rounding.
[[nodiscard]] constexpr Float_Decimal generate_decimal(
        u64 significand,
        s32 power,
        bool lower_closer,
        bool negative,
        u32 limit,
        bool shortest) noexcept {
    NOSTD_ASSERT(significand != 0);
    NOSTD_ASSERT(limit >= 1 && limit <= SIGNIFICANT_DIGIT_LIMIT);

    s32 exponent = estimate_log10(significand, power);
    Wide numer;
    Wide denom;
    Wide low;
    Wide high;
    scale_decimal(significand, power, lower_closer, shortest, exponent, &numer, &denom, &low, &high);
    normalize_decimal(&numer, &denom, &low, &high, shortest, &exponent);

    if (!shortest) {
        u8 text[SIGNIFICANT_DIGIT_LIMIT] = {};
        u32 count                        = 0;
        while (count < limit) {
            Wide rem;
            const u32 digit = wide_divmod_small(numer, denom, &rem);
            NOSTD_ASSERT(digit < 10);
            if (count == 0) NOSTD_ASSERT(digit >= 1);
            const bool last = count + 1 == limit;
            bool round_up   = false;
            if (last) {
                const s32 cmp = wide_compare_twice(rem, denom);
                if (cmp > 0)       round_up = true;
                else if (cmp == 0) round_up = (digit % 2u) != 0;
            }
            text[count] = static_cast<u8>(digit);
            count += 1;
            if (last) {
                if (round_up) carry_decimal_digit(text, count, &exponent);
                break;
            }
            numer = rem;
            wide_mul_u64(&numer, 10);
        }

        Float_Decimal result;
        store_decimal(&result, text, count, exponent, negative);
        return result;
    }

    const bool even = (significand & 1ull) == 0;
    u8 prefix[DECIMAL_DIGIT_CAPACITY] = {};
    u32 count                         = 0;
    Decimal_Candidate best;
    while (count < limit) {
        Wide rem;
        const u32 digit = wide_divmod_small(numer, denom, &rem);
        NOSTD_ASSERT(digit < 10);
        if (count == 0) NOSTD_ASSERT(digit >= 1);

        const s32 down_cmp   = wide_compare(rem, low);
        Wide gap             = denom;
        wide_sub(&gap, rem);
        const s32 up_cmp     = wide_compare(gap, high);
        const bool down_ok   = wide_is_zero(rem) || down_cmp < 0 || (down_cmp == 0 && even);
        const bool up_ok     = up_cmp < 0 || (up_cmp == 0 && even);
        const s32 half       = wide_compare_twice(rem, denom);
        const bool closer_up = half > 0 || (half == 0 && (digit % 2u) != 0);
        const bool last      = count + 1 == limit;

        if (closer_up) {
            if (up_ok) consider_rounded(&best, prefix, count, digit, true, exponent, false, true);
            if (down_ok) {
                consider_rounded(&best, prefix, count, digit, false, exponent, wide_is_zero(rem), false);
            }
        } else {
            if (down_ok) {
                consider_rounded(&best, prefix, count, digit, false, exponent, wide_is_zero(rem), true);
            }
            if (up_ok) consider_rounded(&best, prefix, count, digit, true, exponent, false, false);
        }
        if (last && !best.found) {
            consider_rounded(&best, prefix, count, digit, closer_up, exponent, !closer_up && wide_is_zero(rem), true);
        }

        prefix[count] = static_cast<u8>(digit);
        count += 1;
        if (wide_is_zero(rem) || last) break;

        numer = rem;
        wide_mul_u64(&numer, 10);
        wide_mul_u64(&low, 10);
        wide_mul_u64(&high, 10);
    }

    consider_exact_integer(&best, significand, power);
    NOSTD_ASSERT(best.found);

    Float_Decimal result;
    store_decimal(&result, best.digit, best.count, best.exponent, negative);
    return result;
}

[[nodiscard]] constexpr Float_Decimal decimal_from_f64(f64 value, u32 limit, bool shortest) noexcept {
    const u64 bits      = bit_cast<u64>(value);
    const bool negative = (bits >> 63) != 0;
    const u64 exponent  = (bits >> 52) & 0x7FFull;
    const u64 fraction  = bits & 0x000FFFFFFFFFFFFFull;
    Float_Decimal result;
    if (exponent == 0x7FFull) [[unlikely]] {
        if (fraction == 0) {
            result.infinite = true;
            result.negative = negative;
        } else {
            result.nan = true;
        }
        return result;
    }

    u64 significand = 0;
    s32 power       = 0;
    if (exponent == 0) {
        significand = fraction;
        power       = -1074;
    } else {
        significand = fraction | (u64{1} << 52);
        power       = static_cast<s32>(exponent) - 1023 - 52;
    }
    if (significand == 0) {
        result.negative = negative;
        return result;
    }

    const bool lower_closer = fraction == 0 && exponent > 1;
    const u32 digits        = shortest ? FLOAT64_SHORTEST_DIGITS : limit;
    return generate_decimal(significand, power, lower_closer, negative, digits, shortest);
}

[[nodiscard]] constexpr Float_Decimal decimal_from_f32(f32 value) noexcept {
    const u32 bits      = bit_cast<u32>(value);
    const bool negative = (bits >> 31) != 0;
    const u32 exponent  = (bits >> 23) & 0xFFu;
    const u32 fraction  = bits & 0x007FFFFFu;
    Float_Decimal result;
    if (exponent == 0xFFu) [[unlikely]] {
        if (fraction == 0) {
            result.infinite = true;
            result.negative = negative;
        } else {
            result.nan = true;
        }
        return result;
    }

    u64 significand = 0;
    s32 power       = 0;
    if (exponent == 0) {
        significand = fraction;
        power       = -149;
    } else {
        significand = fraction | (u32{1} << 23);
        power       = static_cast<s32>(exponent) - 127 - 23;
    }
    if (significand == 0) {
        result.negative = negative;
        return result;
    }

    const bool lower_closer = fraction == 0 && exponent > 1;
    return generate_decimal(significand, power, lower_closer, negative, FLOAT32_SHORTEST_DIGITS, true);
}

} // namespace detail

[[nodiscard]] constexpr Float_Decimal float_to_decimal(f64 value) noexcept {
    return detail::decimal_from_f64(value, 0, true);
}

[[nodiscard]] constexpr Float_Decimal float_to_decimal(f32 value) noexcept {
    return detail::decimal_from_f32(value);
}

[[nodiscard]] constexpr Float_Decimal float_to_decimal(f64 value, u8 significant_digits) noexcept {
    NOSTD_ASSERT(significant_digits >= 1 && significant_digits <= detail::SIGNIFICANT_DIGIT_LIMIT);
    return detail::decimal_from_f64(value, significant_digits, false);
}

[[nodiscard]] constexpr Float_Decimal float_to_decimal(f32 value, u8 significant_digits) noexcept {
    return float_to_decimal(static_cast<f64>(value), significant_digits);
}

// Exact fixed digits for a finite value below 2^64. precision 0 rounds the
// integer and ties go to an even integer. A wider fraction rounds ties so the
// last kept digit is even.
[[nodiscard]] constexpr Fixed_Digits fixed_digits(f64 value, u8 precision) noexcept {
    NOSTD_ASSERT(value >= 0.0 && value < F64_TWO_POW_64);
    NOSTD_ASSERT(precision <= detail::SIGNIFICANT_DIGIT_LIMIT);

    Fixed_Digits result;
    u64 significand = 0;
    s32 power       = 0;
    detail::decompose_finite(value, &significand, &power);

    u64 whole = 0;
    u64 frac  = 0;
    s32 shift = 0;
    if (power >= 0) {
        NOSTD_ASSERT(power < 64);
        NOSTD_ASSERT(power == 0 || significand <= (U64_MAX >> static_cast<u32>(power)));
        whole = significand << static_cast<u32>(power);
    } else {
        shift = -power;
        if (shift >= 64) {
            frac = significand;
        } else {
            whole = significand >> static_cast<u32>(shift);
            frac  = significand & ((u64{1} << static_cast<u32>(shift)) - 1);
        }
    }

    if (precision == 0) {
        if (frac != 0 && shift > 0 && shift < 128) {
            const detail::U128 product = detail::mul64(frac, 1);
            const bool half            = detail::u128_bit(product, shift - 1);
            const bool sticky          = detail::u128_any_below(product, shift - 1);
            u64 extra                  = detail::u128_shift_right(product, shift).low;
            if (half && (sticky || ((whole + extra) & 1ull) != 0)) extra += 1;
            whole += extra;
        }
        result.whole = whole;
        return result;
    }

    const u64 scale = detail::pow10_u64(precision);
    u64 digits      = 0;
    if (frac != 0 && shift > 0 && shift < 128) {
        digits = detail::shift_right_round_even(detail::mul64(frac, scale), shift);
    }
    if (scale > 0 && digits >= scale) {
        whole += digits / scale;
        digits %= scale;
    }

    result.whole  = whole;
    result.digits = digits;
    return result;
}

} // namespace nostd
