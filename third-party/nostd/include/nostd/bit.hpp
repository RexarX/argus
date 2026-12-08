#pragma once

#include <nostd/meta.hpp>
#include <nostd/types.hpp>

// Clang targeting Windows defines _MSC_VER, and its <intrin.h> includes every
// x86 intrinsic header. These functions only need the bit-scan builtins there.
#if defined(_MSC_VER) && !defined(__clang__)
#include <intrin.h>
#endif

namespace nostd {

template <typename To, typename From>
[[nodiscard]] constexpr To bit_cast(const From &from) noexcept {
    static_assert(sizeof(To) == sizeof(From), "bit_cast requires equal sizes!");
    return __builtin_bit_cast(To, from);
}

namespace detail {

// Precondition: value != 0.
[[nodiscard]] constexpr u32 clz64_portable(u64 value) noexcept {
    u32 count = 0;
    u64 bit   = u64{1} << 63;
    while ((value & bit) == 0) {
        count += 1;
        bit >>= 1;
    }
    return count;
}

// Precondition: value != 0.
[[nodiscard]] constexpr u32 ctz64_portable(u64 value) noexcept {
    u32 count = 0;
    while ((value & 1ull) == 0) {
        count += 1;
        value >>= 1;
    }
    return count;
}

// Precondition: value != 0.
[[nodiscard]] inline u32 clz64_intrinsic(u64 value) noexcept {
#if !defined(_MSC_VER) || defined(__clang__)
    return static_cast<u32>(__builtin_clzll(value));
#elif defined(_M_X64) || defined(_M_ARM64) || defined(_M_ARM64EC)
    unsigned long i;
    _BitScanReverse64(&i, value);
    return 63u - i;
#else
    unsigned long i;
    if (_BitScanReverse(&i, static_cast<u32>(value >> 32))) return 31u - i;
    _BitScanReverse(&i, static_cast<u32>(value));
    return 63u - i;
#endif
}

// Precondition: value != 0.
[[nodiscard]] inline u32 ctz64_intrinsic(u64 value) noexcept {
#if !defined(_MSC_VER) || defined(__clang__)
    return static_cast<u32>(__builtin_ctzll(value));
#elif defined(_M_X64) || defined(_M_ARM64) || defined(_M_ARM64EC)
    unsigned long i;
    _BitScanForward64(&i, value);
    return i;
#else
    unsigned long i;
    if (_BitScanForward(&i, static_cast<u32>(value))) return i;
    _BitScanForward(&i, static_cast<u32>(value >> 32));
    return 32u + i;
#endif
}

// Precondition: value != 0.
[[nodiscard]] constexpr u32 clz64(u64 value) noexcept {
    if consteval {
        return clz64_portable(value);
    }
    return clz64_intrinsic(value);
}

// Precondition: value != 0.
[[nodiscard]] constexpr u32 ctz64(u64 value) noexcept {
    if consteval {
        return ctz64_portable(value);
    }
    return ctz64_intrinsic(value);
}

// 64x64 -> 128 multiply. Shared by the decimal float printer and the random range helper.
struct U128 {
    u64 low  = 0;
    u64 high = 0;
};

[[nodiscard]] constexpr U128 mul64(u64 left, u64 right) noexcept {
    const u64 left_low   = left & 0xFFFFFFFFull;
    const u64 left_high  = left >> 32;
    const u64 right_low  = right & 0xFFFFFFFFull;
    const u64 right_high = right >> 32;
    const u64 p0         = left_low * right_low;
    const u64 p1         = left_low * right_high;
    const u64 p2         = left_high * right_low;
    const u64 p3         = left_high * right_high;
    const u64 mid        = (p0 >> 32) + (p1 & 0xFFFFFFFFull) + (p2 & 0xFFFFFFFFull);
    U128 result{};
    result.low  = (p0 & 0xFFFFFFFFull) | (mid << 32);
    result.high = p3 + (p1 >> 32) + (p2 >> 32) + (mid >> 32);
    return result;
}

} // namespace detail

// Zero returns the bit width of T.
template <Is_Unsigned_Integer T>
[[nodiscard]] constexpr u32 count_leading_zeros(T value) noexcept {
    static_assert(sizeof(T) <= sizeof(u64), "Up to 64 bits only!");
    constexpr u32 width = sizeof(T) * 8;
    return value == 0 ? width : detail::clz64(static_cast<u64>(value)) - (64u - width);
}

template <Is_Unsigned_Integer T>
[[nodiscard]] constexpr u32 count_trailing_zeros(T value) noexcept {
    static_assert(sizeof(T) <= sizeof(u64), "Up to 64 bits only!");
    return value == 0 ? sizeof(T) * 8 : detail::ctz64(static_cast<u64>(value));
}

template <Is_Unsigned_Integer T>
[[nodiscard]] constexpr u32 count_leading_ones(T value) noexcept {
    return count_leading_zeros(static_cast<T>(~value));
}

template <Is_Unsigned_Integer T>
[[nodiscard]] constexpr u32 count_trailing_ones(T value) noexcept {
    return count_trailing_zeros(static_cast<T>(~value));
}

} // namespace nostd
