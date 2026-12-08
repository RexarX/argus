#include <nostd/math.hpp>

#include <nostd/meta.hpp>
#include <nostd/types.hpp>

#include "check.hpp"

using namespace nostd;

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

void test_math() {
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
