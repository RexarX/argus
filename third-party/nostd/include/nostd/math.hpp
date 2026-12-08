#pragma once

#include <nostd/types.hpp>
#include <nostd/meta.hpp>
#include <nostd/assert.hpp>
#include <nostd/bit.hpp>
#include <nostd/panic.hpp>

#if !defined(_MSC_VER) && (defined(__GNUC__) || defined(__clang__))
#define NOSTD_MATH_NATIVE(name) __builtin_##name
#else
// Some UCRT functions, such as hypotf, are exposed only through <math.h>.
#include <math.h>
#define NOSTD_MATH_NATIVE(name) ::name
#endif

namespace nostd {

inline constexpr f32 F32_PI      = 3.14159265358979323846264338327950288f;
inline constexpr f32 F32_HALF_PI = 1.57079632679489661923132169163975144f;
inline constexpr f32 F32_TAU     = 6.28318530717958647692528676655900577f;
inline constexpr f32 F32_E       = 2.71828182845904523536028747135266250f;
inline constexpr f32 F32_SQRT2   = 1.41421356237309504880168872420969808f;
inline constexpr f32 F32_LN2     = 0.69314718055994530941723212145817657f;
inline constexpr f32 F32_LN10    = 2.30258509299404568401799145468436421f;

inline constexpr f64 F64_PI      = 3.14159265358979323846264338327950288;
inline constexpr f64 F64_HALF_PI = 1.57079632679489661923132169163975144;
inline constexpr f64 F64_TAU     = 6.28318530717958647692528676655900577;
inline constexpr f64 F64_E       = 2.71828182845904523536028747135266250;
inline constexpr f64 F64_SQRT2   = 1.41421356237309504880168872420969808;
inline constexpr f64 F64_LN2     = 0.69314718055994530941723212145817657;
inline constexpr f64 F64_LN10    = 2.30258509299404568401799145468436421;

template <Is_Less_Comparable T>
[[nodiscard]] constexpr const T &min(const T &left, const T &right) noexcept {
    return (left < right) ? left : right;
}

template <Is_Less_Comparable T>
[[nodiscard]] constexpr const T &max(const T &left, const T &right) noexcept {
    return (right < left) ? left : right;
}

// Returns one of the three arguments. Panics when `low` is greater than `high`.
template <Is_Less_Comparable T>
[[nodiscard]] constexpr const T &clamp(const T &value, const T &low, const T &high) noexcept {
    if (high < low) [[unlikely]] {
        NOSTD_ASSERT(!(high < low), "Low (%) must be less than or equal to high (%)!", low, high);
        NOSTD_PANIC("clamp() expects low <= high!");
    }

    if (value < low)  return low;
    if (high < value) return high;
    return value;
}

// Angles are in radians. Each operation returns the same type as its arguments.

[[nodiscard]] inline f32 sin(f32 angle) noexcept {
    return NOSTD_MATH_NATIVE(sinf)(angle);
}

[[nodiscard]] inline f64 sin(f64 angle) noexcept {
    return NOSTD_MATH_NATIVE(sin)(angle);
}

[[nodiscard]] inline f32 cos(f32 angle) noexcept {
    return NOSTD_MATH_NATIVE(cosf)(angle);
}

[[nodiscard]] inline f64 cos(f64 angle) noexcept {
    return NOSTD_MATH_NATIVE(cos)(angle);
}

[[nodiscard]] inline f32 tan(f32 angle) noexcept {
    return NOSTD_MATH_NATIVE(tanf)(angle);
}

[[nodiscard]] inline f64 tan(f64 angle) noexcept {
    return NOSTD_MATH_NATIVE(tan)(angle);
}

[[nodiscard]] inline f32 asin(f32 value) noexcept {
    return NOSTD_MATH_NATIVE(asinf)(value);
}

[[nodiscard]] inline f64 asin(f64 value) noexcept {
    return NOSTD_MATH_NATIVE(asin)(value);
}

[[nodiscard]] inline f32 acos(f32 value) noexcept {
    return NOSTD_MATH_NATIVE(acosf)(value);
}

[[nodiscard]] inline f64 acos(f64 value) noexcept {
    return NOSTD_MATH_NATIVE(acos)(value);
}

[[nodiscard]] inline f32 atan(f32 value) noexcept {
    return NOSTD_MATH_NATIVE(atanf)(value);
}

[[nodiscard]] inline f64 atan(f64 value) noexcept {
    return NOSTD_MATH_NATIVE(atan)(value);
}

[[nodiscard]] inline f32 atan2(f32 y, f32 x) noexcept {
    return NOSTD_MATH_NATIVE(atan2f)(y, x);
}

[[nodiscard]] inline f64 atan2(f64 y, f64 x) noexcept {
    return NOSTD_MATH_NATIVE(atan2)(y, x);
}

[[nodiscard]] inline f32 sinh(f32 value) noexcept {
    return NOSTD_MATH_NATIVE(sinhf)(value);
}

[[nodiscard]] inline f64 sinh(f64 value) noexcept {
    return NOSTD_MATH_NATIVE(sinh)(value);
}

[[nodiscard]] inline f32 cosh(f32 value) noexcept {
    return NOSTD_MATH_NATIVE(coshf)(value);
}

[[nodiscard]] inline f64 cosh(f64 value) noexcept {
    return NOSTD_MATH_NATIVE(cosh)(value);
}

[[nodiscard]] inline f32 tanh(f32 value) noexcept {
    return NOSTD_MATH_NATIVE(tanhf)(value);
}

[[nodiscard]] inline f64 tanh(f64 value) noexcept {
    return NOSTD_MATH_NATIVE(tanh)(value);
}

[[nodiscard]] inline f32 asinh(f32 value) noexcept {
    return NOSTD_MATH_NATIVE(asinhf)(value);
}

[[nodiscard]] inline f64 asinh(f64 value) noexcept {
    return NOSTD_MATH_NATIVE(asinh)(value);
}

[[nodiscard]] inline f32 acosh(f32 value) noexcept {
    return NOSTD_MATH_NATIVE(acoshf)(value);
}

[[nodiscard]] inline f64 acosh(f64 value) noexcept {
    return NOSTD_MATH_NATIVE(acosh)(value);
}

[[nodiscard]] inline f32 atanh(f32 value) noexcept {
    return NOSTD_MATH_NATIVE(atanhf)(value);
}

[[nodiscard]] inline f64 atanh(f64 value) noexcept {
    return NOSTD_MATH_NATIVE(atanh)(value);
}

[[nodiscard]] inline f32 log(f32 value) noexcept {
    return NOSTD_MATH_NATIVE(logf)(value);
}

[[nodiscard]] inline f64 log(f64 value) noexcept {
    return NOSTD_MATH_NATIVE(log)(value);
}

[[nodiscard]] inline f32 log10(f32 value) noexcept {
    return NOSTD_MATH_NATIVE(log10f)(value);
}

[[nodiscard]] inline f64 log10(f64 value) noexcept {
    return NOSTD_MATH_NATIVE(log10)(value);
}

[[nodiscard]] inline f32 log2(f32 value) noexcept {
    return NOSTD_MATH_NATIVE(log2f)(value);
}

[[nodiscard]] inline f64 log2(f64 value) noexcept {
    return NOSTD_MATH_NATIVE(log2)(value);
}

[[nodiscard]] inline f32 exp(f32 value) noexcept {
    return NOSTD_MATH_NATIVE(expf)(value);
}

[[nodiscard]] inline f64 exp(f64 value) noexcept {
    return NOSTD_MATH_NATIVE(exp)(value);
}

[[nodiscard]] inline f32 exp2(f32 value) noexcept {
    return NOSTD_MATH_NATIVE(exp2f)(value);
}

[[nodiscard]] inline f64 exp2(f64 value) noexcept {
    return NOSTD_MATH_NATIVE(exp2)(value);
}

[[nodiscard]] inline f32 sqrt(f32 value) noexcept {
    return NOSTD_MATH_NATIVE(sqrtf)(value);
}

[[nodiscard]] inline f64 sqrt(f64 value) noexcept {
    return NOSTD_MATH_NATIVE(sqrt)(value);
}

[[nodiscard]] inline f32 cbrt(f32 value) noexcept {
    return NOSTD_MATH_NATIVE(cbrtf)(value);
}

[[nodiscard]] inline f64 cbrt(f64 value) noexcept {
    return NOSTD_MATH_NATIVE(cbrt)(value);
}

[[nodiscard]] inline f32 ceil(f32 value) noexcept {
    return NOSTD_MATH_NATIVE(ceilf)(value);
}

[[nodiscard]] inline f64 ceil(f64 value) noexcept {
    return NOSTD_MATH_NATIVE(ceil)(value);
}

[[nodiscard]] inline f32 floor(f32 value) noexcept {
    return NOSTD_MATH_NATIVE(floorf)(value);
}

[[nodiscard]] inline f64 floor(f64 value) noexcept {
    return NOSTD_MATH_NATIVE(floor)(value);
}

[[nodiscard]] inline f32 round(f32 value) noexcept {
    return NOSTD_MATH_NATIVE(roundf)(value);
}

[[nodiscard]] inline f64 round(f64 value) noexcept {
    return NOSTD_MATH_NATIVE(round)(value);
}

[[nodiscard]] inline f32 trunc(f32 value) noexcept {
    return NOSTD_MATH_NATIVE(truncf)(value);
}

[[nodiscard]] inline f64 trunc(f64 value) noexcept {
    return NOSTD_MATH_NATIVE(trunc)(value);
}

[[nodiscard]] inline f32 pow(f32 base, f32 exponent) noexcept {
    return NOSTD_MATH_NATIVE(powf)(base, exponent);
}

[[nodiscard]] inline f64 pow(f64 base, f64 exponent) noexcept {
    return NOSTD_MATH_NATIVE(pow)(base, exponent);
}

[[nodiscard]] inline f32 hypot(f32 left, f32 right) noexcept {
    return NOSTD_MATH_NATIVE(hypotf)(left, right);
}

[[nodiscard]] inline f64 hypot(f64 left, f64 right) noexcept {
    return NOSTD_MATH_NATIVE(hypot)(left, right);
}

[[nodiscard]] inline f32 fma(f32 left, f32 right, f32 addend) noexcept {
    return NOSTD_MATH_NATIVE(fmaf)(left, right, addend);
}

[[nodiscard]] inline f64 fma(f64 left, f64 right, f64 addend) noexcept {
    return NOSTD_MATH_NATIVE(fma)(left, right, addend);
}

[[nodiscard]] inline f32 mod(f32 dividend, f32 divisor) noexcept {
    return NOSTD_MATH_NATIVE(fmodf)(dividend, divisor);
}

[[nodiscard]] inline f64 mod(f64 dividend, f64 divisor) noexcept {
    return NOSTD_MATH_NATIVE(fmod)(dividend, divisor);
}

[[nodiscard]] inline f32 remainder(f32 dividend, f32 divisor) noexcept {
    return NOSTD_MATH_NATIVE(remainderf)(dividend, divisor);
}

[[nodiscard]] inline f64 remainder(f64 dividend, f64 divisor) noexcept {
    return NOSTD_MATH_NATIVE(remainder)(dividend, divisor);
}

[[nodiscard]] inline f32 abs(f32 value) noexcept {
    return NOSTD_MATH_NATIVE(fabsf)(value);
}

[[nodiscard]] inline f64 abs(f64 value) noexcept {
    return NOSTD_MATH_NATIVE(fabs)(value);
}

[[nodiscard]] constexpr f32 copysign(f32 magnitude, f32 sign) noexcept {
    if consteval {
        constexpr u32 SIGN_BIT = u32{1} << 31;
        return bit_cast<f32>((bit_cast<u32>(magnitude) & ~SIGN_BIT) | (bit_cast<u32>(sign) & SIGN_BIT));
    }
    return NOSTD_MATH_NATIVE(copysignf)(magnitude, sign);
}

[[nodiscard]] constexpr f64 copysign(f64 magnitude, f64 sign) noexcept {
    if consteval {
        constexpr u64 SIGN_BIT = u64{1} << 63;
        return bit_cast<f64>((bit_cast<u64>(magnitude) & ~SIGN_BIT) | (bit_cast<u64>(sign) & SIGN_BIT));
    }
    return NOSTD_MATH_NATIVE(copysign)(magnitude, sign);
}

// Parenthesized names avoid expansion of C math macros.
[[nodiscard]] constexpr bool (isfinite)(f32 value) noexcept {
    if consteval {
        return (bit_cast<u32>(value) & 0x7FFFFFFFu) < 0x7F800000u;
    }
    return (NOSTD_MATH_NATIVE(isfinite))(value);
}

[[nodiscard]] constexpr bool (isfinite)(f64 value) noexcept {
    if consteval {
        return (bit_cast<u64>(value) & 0x7FFFFFFFFFFFFFFFull) < 0x7FF0000000000000ull;
    }
    return (NOSTD_MATH_NATIVE(isfinite))(value);
}

[[nodiscard]] constexpr bool (isnan)(f32 value) noexcept {
    if consteval {
        return (bit_cast<u32>(value) & 0x7FFFFFFFu) > 0x7F800000u;
    }
    return (NOSTD_MATH_NATIVE(isnan))(value);
}

[[nodiscard]] constexpr bool (isnan)(f64 value) noexcept {
    if consteval {
        return (bit_cast<u64>(value) & 0x7FFFFFFFFFFFFFFFull) > 0x7FF0000000000000ull;
    }
    return (NOSTD_MATH_NATIVE(isnan))(value);
}

[[nodiscard]] constexpr f32 saturate(f32 value) noexcept {
    return value < 0.0f ? 0.0f : value > 1.0f ? 1.0f : value;
}

[[nodiscard]] constexpr f64 saturate(f64 value) noexcept {
    return value < 0.0 ? 0.0 : value > 1.0 ? 1.0 : value;
}

[[nodiscard]] inline f32 frac(f32 value) noexcept {
    return value - floor(value);
}

[[nodiscard]] inline f64 frac(f64 value) noexcept {
    return value - floor(value);
}

[[nodiscard]] constexpr f32 lerp(f32 start, f32 end, f32 amount) noexcept {
    return start + (end - start) * amount;
}

[[nodiscard]] constexpr f64 lerp(f64 start, f64 end, f64 amount) noexcept {
    return start + (end - start) * amount;
}

[[nodiscard]] constexpr f32 inv_lerp(f32 start, f32 end, f32 amount) {
    NOSTD_ASSERT(end != start, "start and end cannot be equal!");
    return (amount - start) / (end - start);
}

[[nodiscard]] constexpr f64 inv_lerp(f64 start, f64 end, f64 amount) {
    NOSTD_ASSERT(end != start, "start and end cannot be equal!");
    return (amount - start) / (end - start);
}

[[nodiscard]] constexpr f32 remap(f32 in_min, f32 in_max, f32 out_min, f32 out_max, f32 amount) {
    return lerp(out_min, out_max, inv_lerp(in_min, in_max, amount));
}

[[nodiscard]] constexpr f64 remap(f64 in_min, f64 in_max, f64 out_min, f64 out_max, f64 amount) {
    return lerp(out_min, out_max, inv_lerp(in_min, in_max, amount));
}

[[nodiscard]] constexpr f32 smoothstep(f32 edge0, f32 edge1, f32 x) noexcept {
    NOSTD_ASSERT(edge0 != edge1, "edge0 and edge1 cannot be equal!");
    const f32 t = clamp((x - edge0) / (edge1 - edge0), 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

[[nodiscard]] constexpr f64 smoothstep(f64 edge0, f64 edge1, f64 x) noexcept {
    NOSTD_ASSERT(edge0 != edge1, "edge0 and edge1 cannot be equal!");
    const f64 t = clamp((x - edge0) / (edge1 - edge0), 0.0, 1.0);
    return t * t * (3.0 - 2.0 * t);
}

[[nodiscard]] constexpr f32 smootherstep(f32 edge0, f32 edge1, f32 x) noexcept {
    NOSTD_ASSERT(edge0 != edge1, "edge0 and edge1 cannot be equal!");
    const f32 t = clamp((x - edge0) / (edge1 - edge0), 0.0f, 1.0f);
    return t * t * t * (t * (t * 6.0f - 15.0f) + 10.0f);
}

[[nodiscard]] constexpr f64 smootherstep(f64 edge0, f64 edge1, f64 x) noexcept {
    NOSTD_ASSERT(edge0 != edge1, "edge0 and edge1 cannot be equal!");
    const f64 t = clamp((x - edge0) / (edge1 - edge0), 0.0, 1.0);
    return t * t * t * (t * (t * 6.0 - 15.0) + 10.0);
}

[[nodiscard]] constexpr f32 ease_in(f32 t) noexcept {
    return t * t;
}

[[nodiscard]] constexpr f64 ease_in(f64 t) noexcept {
    return t * t;
}

[[nodiscard]] constexpr f32 ease_out(f32 t) noexcept {
    return t * (2.0f - t);
}

[[nodiscard]] constexpr f64 ease_out(f64 t) noexcept {
    return t * (2.0 - t);
}

[[nodiscard]] constexpr f32 ease_in_out(f32 t) noexcept {
    return (t < 0.5f) ? (2.0f * t * t) : (1.0f - 2.0f * (1.0f - t) * (1.0f - t));
}

[[nodiscard]] constexpr f64 ease_in_out(f64 t) noexcept {
    return (t < 0.5) ? (2.0 * t * t) : (1.0 - 2.0 * (1.0 - t) * (1.0 - t));
}

#undef NOSTD_MATH_NATIVE

} // namespace nostd
