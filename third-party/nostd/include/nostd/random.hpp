#pragma once

#include <nostd/assert.hpp>
#include <nostd/bit.hpp>
#include <nostd/meta.hpp>
#include <nostd/panic.hpp>
#include <nostd/platform.hpp>
#include <nostd/slice.hpp>
#include <nostd/types.hpp>

namespace nostd {

// xoshiro256++. All-zero is not a valid state: seed it with create_random_state.
// The fast generator is for games and simulation. It is not a CSPRNG.
struct Random_State {
    u64 s[4] = {};
};

namespace detail {

[[nodiscard]] constexpr u64 splitmix64(u64 *state) noexcept {
    *state += 0x9e3779b97f4a7c15ull;
    u64 mixed = *state;
    mixed = (mixed ^ (mixed >> 30)) * 0xbf58476d1ce4e5b9ull;
    mixed = (mixed ^ (mixed >> 27)) * 0x94d049bb133111ebull;
    return mixed ^ (mixed >> 31);
}

[[nodiscard]] constexpr u64 rotate_left(u64 value, u32 shift) noexcept {
    return (value << shift) | (value >> (64u - shift));
}

template <Is_Integer T>
struct Random_Unsigned;

template <> struct Random_Unsigned<s8> { using Type = u8; };
template <> struct Random_Unsigned<u8> { using Type = u8; };
template <> struct Random_Unsigned<s16> { using Type = u16; };
template <> struct Random_Unsigned<u16> { using Type = u16; };
template <> struct Random_Unsigned<s32> { using Type = u32; };
template <> struct Random_Unsigned<u32> { using Type = u32; };
template <> struct Random_Unsigned<long> { using Type = unsigned long; };
template <> struct Random_Unsigned<unsigned long> { using Type = unsigned long; };
template <> struct Random_Unsigned<s64> { using Type = u64; };
template <> struct Random_Unsigned<u64> { using Type = u64; };

} // namespace detail

// Expands one seed word into a full state with splitmix64.
[[nodiscard]] constexpr Random_State create_random_state(u64 seed) noexcept {
    Random_State state{};
    state.s[0] = detail::splitmix64(&seed);
    state.s[1] = detail::splitmix64(&seed);
    state.s[2] = detail::splitmix64(&seed);
    state.s[3] = detail::splitmix64(&seed);
    return state;
}

constexpr u64 get_random_u64(Random_State *state) noexcept {
    NOSTD_ASSERT(state != nullptr);
    NOSTD_ASSERT(
            state->s[0] != 0 || state->s[1] != 0 || state->s[2] != 0 || state->s[3] != 0,
            "Random state is zero. Seed it with create_random_state!");

    const u64 result = detail::rotate_left(state->s[0] + state->s[3], 23) + state->s[0];
    const u64 mixed  = state->s[1] << 17;
    state->s[2] ^= state->s[0];
    state->s[3] ^= state->s[1];
    state->s[1] ^= state->s[2];
    state->s[0] ^= state->s[3];
    state->s[2] ^= mixed;
    state->s[3] = detail::rotate_left(state->s[3], 45);
    return result;
}

// Advances 2^128 steps. Independent streams for each thread start this far apart.
constexpr void jump(Random_State *state) noexcept {
    NOSTD_ASSERT(state != nullptr);
    constexpr u64 JUMP[4] = {
            0x180ec6d33cfd0abaull,
            0xd5a61266f0c9392cull,
            0xa9582618e03fc9aaull,
            0x39abdc4529b1661cull,
    };

    u64 s0 = 0;
    u64 s1 = 0;
    u64 s2 = 0;
    u64 s3 = 0;
    for (u32 word = 0; word < 4; word += 1) {
        for (u32 bit = 0; bit < 64; bit += 1) {
            if ((JUMP[word] & (u64{1} << bit)) != 0) {
                s0 ^= state->s[0];
                s1 ^= state->s[1];
                s2 ^= state->s[2];
                s3 ^= state->s[3];
            }
            get_random_u64(state);
        }
    }
    state->s[0] = s0;
    state->s[1] = s1;
    state->s[2] = s2;
    state->s[3] = s3;
}

[[nodiscard]] constexpr u32 get_random_u32(Random_State *state) noexcept {
    return static_cast<u32>(get_random_u64(state) >> 32);
}

[[nodiscard]] constexpr bool get_random_bool(Random_State *state) noexcept {
    return (get_random_u64(state) >> 63) != 0;
}

// [0, 1). 53 bits, which is the whole f64 mantissa.
[[nodiscard]] constexpr f64 get_random_f64(Random_State *state) noexcept {
    return static_cast<f64>(get_random_u64(state) >> 11) * 0x1p-53;
}

// [0, 1). 24 bits, which is the whole f32 mantissa.
[[nodiscard]] constexpr f32 get_random_f32(Random_State *state) noexcept {
    return static_cast<f32>(get_random_u64(state) >> 40) * 0x1p-24f;
}

namespace detail {

// Lemire's nearly-divisionless map onto [0, count). `count` must not be 0.
[[nodiscard]] constexpr u64 random_below(Random_State *state, u64 count) noexcept {
    NOSTD_ASSERT(count != 0, "Random range is empty!");

    u64 draw_bits = get_random_u64(state);
    U128 product  = mul64(draw_bits, count);
    if (product.low < count) {
        const u64 threshold = (0ull - count) % count;
        while (product.low < threshold) {
            draw_bits = get_random_u64(state);
            product   = mul64(draw_bits, count);
        }
    }
    return product.high;
}

template <typename Draw>
[[nodiscard]] inline u64 random_below(Draw draw, u64 count) noexcept {
    NOSTD_ASSERT(count != 0, "Random range is empty!");

    u64 draw_bits = draw();
    U128 product  = mul64(draw_bits, count);
    if (product.low < count) {
        const u64 threshold = (0ull - count) % count;
        while (product.low < threshold) {
            draw_bits = draw();
            product   = mul64(draw_bits, count);
        }
    }
    return product.high;
}

} // namespace detail

// Inclusive. Every value in the interval is equally likely. `min` may be above `max`.
template <Is_Integer T>
[[nodiscard]] constexpr T get_random_range(Random_State *state, T min, T max) noexcept {
    NOSTD_ASSERT(state != nullptr);
    if (max < min) {
        const T swapped = min;
        min             = max;
        max             = swapped;
    }

    using Unsigned = typename detail::Random_Unsigned<T>::Type;
    const auto low  = static_cast<Unsigned>(min);
    const auto high = static_cast<Unsigned>(max);
    const auto span = static_cast<Unsigned>(high - low);
    if (span == static_cast<Unsigned>(~Unsigned{0})) {
        const u64 bits = get_random_u64(state);
        if constexpr (sizeof(Unsigned) >= sizeof(u64)) {
            return static_cast<T>(static_cast<Unsigned>(bits));
        } else {
            return static_cast<T>(static_cast<Unsigned>(bits >> (64u - sizeof(Unsigned) * 8u)));
        }
    }

    const u64 count = static_cast<u64>(span) + 1ull;
    const u64 pick  = detail::random_below(state, count);
    return static_cast<T>(static_cast<Unsigned>(low + static_cast<Unsigned>(pick)));
}

// [min, max). `min` may be above `max`.
template <Is_Floating T>
[[nodiscard]] constexpr T get_random_range(Random_State *state, T min, T max) noexcept {
    NOSTD_ASSERT(state != nullptr);

    if (max < min) {
        const T swapped = min;
        min             = max;
        max             = swapped;
    }
    if (min == max) return min;

    const T unit = sizeof(T) == sizeof(f32) ? static_cast<T>(get_random_f32(state)) : static_cast<T>(get_random_f64(state));
    T result     = static_cast<T>(min + (max - min) * unit);
    if (result >= max) result = min;
    return result;
}

template <Is_Trivial_Value T>
constexpr void shuffle(Random_State *state, Slice<T> values) noexcept {
    NOSTD_ASSERT(state != nullptr);
    NOSTD_ASSERT(values.data != nullptr || values.size == 0);
    if (values.size <= 1) return;

    for (usize index = values.size; index > 1; index -= 1) {
        const auto chosen = static_cast<usize>(get_random_range(state, usize{0}, index - 1));
        if (chosen == index - 1) continue;
        const T saved          = values.data[chosen];
        values.data[chosen]    = values.data[index - 1];
        values.data[index - 1] = saved;
    }
}

// Null when `values` is empty.
template <typename T>
[[nodiscard]] constexpr T *pick_random(Random_State *state, Slice<T> values) noexcept {
    NOSTD_ASSERT(state != nullptr);
    NOSTD_ASSERT(values.data != nullptr || values.size == 0);
    if (values.size == 0) return nullptr;

    const auto index = static_cast<usize>(get_random_range(state, usize{0}, values.size - 1));
    return values.data + index;
}

// The process seed is drawn from the OS CSPRNG before main. Each thread jumps
// 2^128 steps per earlier thread, so streams do not overlap. set_random_seed
// replaces the process seed and reseeds the calling thread.
NOSTD_API void set_random_seed(u64 seed) noexcept;
[[nodiscard]] NOSTD_API u64 get_random_seed() noexcept;
[[nodiscard]] NOSTD_API Random_State *get_random_state() noexcept;

[[nodiscard]] inline u64 get_random_u64() noexcept {
    return get_random_u64(get_random_state());
}

[[nodiscard]] inline u32 get_random_u32() noexcept {
    return get_random_u32(get_random_state());
}

[[nodiscard]] inline bool get_random_bool() noexcept {
    return get_random_bool(get_random_state());
}

[[nodiscard]] inline f64 get_random_f64() noexcept {
    return get_random_f64(get_random_state());
}

[[nodiscard]] inline f32 get_random_f32() noexcept {
    return get_random_f32(get_random_state());
}

template <Is_Integer T>
[[nodiscard]] inline T get_random_range(T min, T max) noexcept {
    return get_random_range(get_random_state(), min, max);
}

template <Is_Floating T>
[[nodiscard]] inline T get_random_range(T min, T max) noexcept {
    return get_random_range(get_random_state(), min, max);
}

template <Is_Trivial_Value T>
inline void shuffle(Slice<T> values) noexcept {
    shuffle(get_random_state(), values);
}

template <typename T>
[[nodiscard]] inline T *pick_random(Slice<T> values) noexcept {
    return pick_random(get_random_state(), values);
}

// OS CSPRNG. Failure is recoverable from try_fill_secure_random.
// fill_secure_random panics instead.
[[nodiscard]] NOSTD_API bool try_fill_secure_random(void *data, usize size) noexcept;
NOSTD_API void fill_secure_random(void *data, usize size) noexcept;
[[nodiscard]] NOSTD_API u64 get_secure_random_u64() noexcept;

template <Is_Integer T>
[[nodiscard]] T get_secure_random_range(T min, T max) noexcept {
    if (max < min) {
        const T swapped = min;
        min             = max;
        max             = swapped;
    }

    using Unsigned = typename detail::Random_Unsigned<T>::Type;
    const auto low  = static_cast<Unsigned>(min);
    const auto high = static_cast<Unsigned>(max);
    const auto span = static_cast<Unsigned>(high - low);
    if (span == static_cast<Unsigned>(~Unsigned{0})) {
        Unsigned word = {};
        fill_secure_random(&word, sizeof(word));
        return static_cast<T>(word);
    }

    const u64 count = static_cast<u64>(span) + 1ull;
    const u64 pick  = detail::random_below([]() { return get_secure_random_u64(); }, count);
    return static_cast<T>(static_cast<Unsigned>(low + static_cast<Unsigned>(pick)));
}

} // namespace nostd
