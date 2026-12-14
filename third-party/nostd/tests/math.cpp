#include <nostd/math.hpp>

#include <nostd/bit.hpp>
#include <nostd/meta.hpp>
#include <nostd/types.hpp>

#include "check.hpp"

using namespace nostd;

static_assert(bit_cast<u32>(nostd::copysign(0.0f, -0.0f)) == 0x80000000u);
static_assert(bit_cast<u64>(nostd::copysign(0.0, -0.0)) == 0x8000000000000000ull);

static_assert(lerp(2.0f, 6.0f, 0.5f) == 4.0f);
static_assert(lerp(2.0, 6.0, 1.5) == 8.0);
static_assert(saturate(-1.0f) == 0.0f);
static_assert(saturate(0.5) == 0.5);
static_assert(saturate(2.0) == 1.0);
static_assert(smoothstep(0.0f, 1.0f, -1.0f) == 0.0f);
static_assert(smoothstep(0.0f, 1.0f, 0.5f) == 0.5f);
static_assert(smoothstep(1.0, 0.0, 0.5) == 0.5);
static_assert(smootherstep(0.0f, 1.0f, 0.5f) == 0.5f);
static_assert(smootherstep(0.0, 1.0, 0.0) == 0.0);
static_assert(smootherstep(0.0, 1.0, 1.0) == 1.0);
static_assert(ease_in(0.5f) == 0.25f);
static_assert(ease_out(0.5) == 0.75);
static_assert(ease_in_out(0.25f) == 0.125f);
static_assert(ease_in_out(0.75) == 0.875);
static_assert(Is_Same<decltype(smoothstep(0.0f, 1.0f, 0.5f)), f32>);
static_assert(Is_Same<decltype(smootherstep(0.0, 1.0, 0.5)), f64>);
static_assert(Is_Same<decltype(ease_in(0.5f)), f32>);
static_assert(Is_Same<decltype(ease_out(0.5)), f64>);
static_assert(Is_Same<decltype(ease_in_out(0.5f)), f32>);
static_assert([] {
    const int low   = 1;
    const int high  = 4;
    const int mid   = 3;
    const int below = 0;
    const int above = 9;
    return &min(low, high) == &low && &max(low, high) == &high &&
           &min(low, low) == &low && &max(high, high) == &high &&
           &clamp(mid, low, high) == &mid && &clamp(below, low, high) == &low &&
           &clamp(above, low, high) == &high;
}());
static_assert(Is_Same<decltype(lerp(0.0f, 1.0f, 0.5f)), f32>);
static_assert(Is_Same<decltype(lerp(0.0, 1.0, 0.5)), f64>);

template <Is_Floating T>
static constexpr bool check_float_classification(T finite, T infinity, T nan) {
    return nostd::isfinite(finite) && !nostd::isnan(finite) &&
           !nostd::isfinite(infinity) && !nostd::isnan(infinity) &&
           !nostd::isfinite(nan) && nostd::isnan(nan);
}

constexpr f32 F32_INFINITY = bit_cast<f32>(0x7F800000u);
constexpr f64 F64_INFINITY = bit_cast<f64>(0x7FF0000000000000ull);
static_assert(check_float_classification(-0x1p-149f, F32_INFINITY, F32_NAN));
static_assert(check_float_classification(-0x1p-1074, -F64_INFINITY, -F64_NAN));

template <Is_Floating T>
static void check_native_math(T pi, T epsilon, T large) {
    volatile T runtime_one = T{1};
    const T one            = runtime_one;
    const T angle          = nostd::atan2(one, -one);
    const T expected_angle = T{0.75} * pi;
    CHECK(nostd::abs(angle - expected_angle) <= T{4} * epsilon);
    CHECK(nostd::hypot(one + T{2}, T{4}) == T{5});

    const T diagonal = nostd::hypot(large * one, large);
    CHECK(diagonal > large && diagonal < T{2} * large);
    CHECK(nostd::copysign(one, -T{0}) == -one);
    CHECK(nostd::copysign(-one, T{0}) == one);
    CHECK(nostd::fma(one + epsilon, T{1} - epsilon, T{-1}) == -(epsilon * epsilon));
    CHECK(nostd::remainder(one + T{4}, T{2}) == T{1});
    CHECK(nostd::remainder(one + T{6}, T{2}) == T{-1});
}

void test_math() {
    volatile f32 finite_f32   = -0.0f;
    volatile f32 infinity_f32 = F32_INFINITY;
    volatile f32 nan_f32      = F32_NAN;
    volatile f64 finite_f64   = F64_MAX;
    volatile f64 infinity_f64 = -F64_INFINITY;
    volatile f64 nan_f64      = -F64_NAN;
    CHECK(check_float_classification(finite_f32, infinity_f32, nan_f32));
    CHECK(check_float_classification(finite_f64, infinity_f64, nan_f64));

    check_native_math(F32_PI, F32_EPSILON, F32_MAX / 4.0f);
    check_native_math(F64_PI, F64_EPSILON, F64_MAX / 4.0);

    const f32 half_f32 = 0.5f;
    const f64 half_f64 = 0.5;
    CHECK(nostd::sin(half_f32) > 0.4794f && nostd::sin(half_f32) < 0.4795f);
    CHECK(nostd::cos(half_f64) > 0.8775 && nostd::cos(half_f64) < 0.8776);
    CHECK(nostd::pow(2.0f, 3.0f) == 8.0f);
    CHECK(nostd::sqrt(4.0) == 2.0);
    CHECK(nostd::mod(-5.0, 2.0) == -1.0);
    CHECK(nostd::abs(-half_f32) == half_f32);
    CHECK(nostd::lerp(2.0f, 6.0f, 0.5f) == 4.0f);
    CHECK(nostd::lerp(2.0, 6.0, 1.5) == 8.0);
    CHECK(nostd::saturate(-1.0) == 0.0);
    CHECK(nostd::saturate(0.5f) == 0.5f);
    CHECK(nostd::saturate(2.0f) == 1.0f);
    CHECK(nostd::frac(1.25) == 0.25);
    CHECK(nostd::frac(-1.25f) == 0.75f);
    CHECK(nostd::smoothstep(0.0f, 1.0f, 0.5f) == 0.5f);
    CHECK(nostd::smootherstep(0.0, 1.0, 0.5) == 0.5);
    CHECK(nostd::ease_in(0.5f) == 0.25f);
    CHECK(nostd::ease_out(0.5) == 0.75);
    CHECK(nostd::ease_in_out(0.5f) == 0.5f);
}
