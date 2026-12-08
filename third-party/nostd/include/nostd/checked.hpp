#pragma once

#include <nostd/assert.hpp>
#include <nostd/compiler.hpp>
#include <nostd/meta.hpp>
#include <nostd/panic.hpp>
#include <nostd/types.hpp>

namespace nostd {

namespace detail {

template <Is_Signed_Integer T>
[[nodiscard]] constexpr T signed_integer_min() noexcept {
    using Type = Remove_CV_Type<T>;
    if constexpr (Is_Same<Type, s8>) {
        return S8_MIN;
    } else if constexpr (Is_Same<Type, s16>) {
        return S16_MIN;
    } else if constexpr (Is_Same<Type, s32>) {
        return S32_MIN;
    } else if constexpr (Is_Same<Type, s64>) {
        return S64_MIN;
    } else if constexpr (Is_Same<Type, long>) {
        static_assert(
                sizeof(long) == sizeof(s32) || sizeof(long) == sizeof(s64),
                "long must be 32 or 64 bits!");
        if constexpr (sizeof(long) == sizeof(s32)) return static_cast<T>(S32_MIN);
        else return static_cast<T>(S64_MIN);
    } else {
        static_assert(sizeof(T) == 0, "Unhandled signed integer!");
        return T{};
    }
}

template <Is_Signed_Integer T>
[[nodiscard]] constexpr T signed_integer_max() noexcept {
    using Type = Remove_CV_Type<T>;
    if constexpr (Is_Same<Type, s8>) {
        return S8_MAX;
    } else if constexpr (Is_Same<Type, s16>) {
        return S16_MAX;
    } else if constexpr (Is_Same<Type, s32>) {
        return S32_MAX;
    } else if constexpr (Is_Same<Type, s64>) {
        return S64_MAX;
    } else if constexpr (Is_Same<Type, long>) {
        static_assert(
                sizeof(long) == sizeof(s32) || sizeof(long) == sizeof(s64),
                "long must be 32 or 64 bits!");
        if constexpr (sizeof(long) == sizeof(s32)) return static_cast<T>(S32_MAX);
        else return static_cast<T>(S64_MAX);
    } else {
        static_assert(sizeof(T) == 0, "Unhandled signed integer!");
        return T{};
    }
}

template <Is_Unsigned_Integer T>
[[nodiscard]] constexpr T unsigned_integer_max() noexcept {
    return static_cast<T>(~T{0});
}

template <Is_Integer T>
[[nodiscard]] constexpr bool add_overflows(T left, T right) noexcept {
    if constexpr (Is_Unsigned_Integer<T>) {
        return right > unsigned_integer_max<T>() - left;
    } else {
        const T max_value = signed_integer_max<T>();
        const T min_value = signed_integer_min<T>();
        if (right > 0) return left > max_value - right;
        if (right < 0) return left < min_value - right;
        return false;
    }
}

template <Is_Integer T>
[[nodiscard]] constexpr bool subtract_overflows(T left, T right) noexcept {
    if constexpr (Is_Unsigned_Integer<T>) {
        return left < right;
    } else {
        const T max_value = signed_integer_max<T>();
        const T min_value = signed_integer_min<T>();
        if (right > 0) return left < min_value + right;
        if (right < 0) return left > max_value + right;
        return false;
    }
}

// Zero is exact. Neither operand is zero in the divisions below, and `min / -1` is not evaluated.
template <Is_Integer T>
[[nodiscard]] constexpr bool multiply_overflows(T left, T right) noexcept {
    if constexpr (Is_Unsigned_Integer<T>) {
        return left != 0 && right > unsigned_integer_max<T>() / left;
    } else {
        if (left == 0 || right == 0) return false;
        const T max_value = signed_integer_max<T>();
        const T min_value = signed_integer_min<T>();
        if (left > 0) {
            if (right > 0) return left > max_value / right;
            return right < min_value / left;
        }
        if (right > 0) return left < min_value / right;
        return right < max_value / left;
    }
}

template <Is_Integer T>
[[nodiscard]] constexpr bool division_overflows(T left, T right) noexcept {
    if (right == 0) return true;
    if constexpr (Is_Signed_Integer<T>) {
        return left == signed_integer_min<T>() && right == T{-1};
    } else {
        return false;
    }
}

template <Is_Integer T>
[[nodiscard]] constexpr bool negate_overflows(T value) noexcept {
    if constexpr (Is_Unsigned_Integer<T>) {
        return value != 0;
    } else {
        return value == signed_integer_min<T>();
    }
}

// Same bits, unsigned. Arithmetic on this type wraps and stays defined.
template <Is_Integer T>
[[nodiscard]] constexpr auto to_unsigned(T value) noexcept {
    using Type = Remove_CV_Type<T>;
    if constexpr (Is_Unsigned_Integer<Type>) {
        return value;
    } else if constexpr (Is_Same<Type, s8>) {
        return static_cast<u8>(value);
    } else if constexpr (Is_Same<Type, s16>) {
        return static_cast<u16>(value);
    } else if constexpr (Is_Same<Type, s32>) {
        return static_cast<u32>(value);
    } else if constexpr (Is_Same<Type, s64>) {
        return static_cast<u64>(value);
    } else if constexpr (Is_Same<Type, long>) {
        return static_cast<unsigned long>(value);
    } else {
        static_assert(sizeof(T) == 0, "Unhandled integer!");
        return value;
    }
}

// Narrow products promote to signed int. Multiply in u32 so u16 * u16 stays defined.
template <Is_Integer T>
[[nodiscard]] constexpr T wrap_multiply(T left, T right) noexcept {
    const auto unsigned_left  = to_unsigned(left);
    const auto unsigned_right = to_unsigned(right);
    using Unsigned = decltype(unsigned_left);
    if constexpr (sizeof(Unsigned) < sizeof(u32)) {
        const u32 product = static_cast<u32>(unsigned_left) * static_cast<u32>(unsigned_right);
        return static_cast<T>(static_cast<Unsigned>(product));
    } else {
        return static_cast<T>(unsigned_left * unsigned_right);
    }
}

} // namespace detail

// Writes `left + right` to `result`. Returns false on overflow and leaves `result` unchanged.
template <Is_Integer T>
[[nodiscard]] constexpr bool try_add(T *result, T left, T right) noexcept {
    NOSTD_ASSERT(result != nullptr);
#if NOSTD_HAS_BUILTIN(__builtin_add_overflow)
    T sum = {};
    if (__builtin_add_overflow(left, right, &sum)) [[unlikely]] {
        return false;
    }
    *result = sum;
    return true;
#else
    if (detail::add_overflows(left, right)) [[unlikely]] {
        return false;
    }
    *result = static_cast<T>(left + right);
    return true;
#endif
}

// Panics when the sum is not representable.
template <Is_Integer T>
[[nodiscard]] constexpr T checked_add(T left, T right) noexcept {
    T result = {};
    if (!try_add(&result, left, right)) [[unlikely]] {
        NOSTD_ASSERT(false, "Integer add overflow: % + %!", left, right);
        NOSTD_PANIC("Integer add overflow!");
    }
    return result;
}

// Sum. Panics on overflow when NOSTD_DEBUG_MODE is set. Otherwise wraps.
template <Is_Integer T>
[[nodiscard]] constexpr T add(T left, T right) noexcept {
#if NOSTD_DEBUG_MODE
    return checked_add(left, right);
#else
    return static_cast<T>(detail::to_unsigned(left) + detail::to_unsigned(right));
#endif
}

// Writes `left - right` to `result`. Returns false on overflow and leaves `result` unchanged.
template <Is_Integer T>
[[nodiscard]] constexpr bool try_subtract(T *result, T left, T right) noexcept {
    NOSTD_ASSERT(result != nullptr);
#if NOSTD_HAS_BUILTIN(__builtin_sub_overflow)
    T difference = {};
    if (__builtin_sub_overflow(left, right, &difference)) [[unlikely]] {
        return false;
    }
    *result = difference;
    return true;
#else
    if (detail::subtract_overflows(left, right)) [[unlikely]] {
        return false;
    }
    *result = static_cast<T>(left - right);
    return true;
#endif
}

// Panics when the difference is not representable.
template <Is_Integer T>
[[nodiscard]] constexpr T checked_subtract(T left, T right) noexcept {
    T result = {};
    if (!try_subtract(&result, left, right)) [[unlikely]] {
        NOSTD_ASSERT(false, "Integer subtract overflow: % - %!", left, right);
        NOSTD_PANIC("Integer subtract overflow!");
    }
    return result;
}

// Difference. Panics on overflow when NOSTD_DEBUG_MODE is set. Otherwise wraps.
template <Is_Integer T>
[[nodiscard]] constexpr T subtract(T left, T right) noexcept {
#if NOSTD_DEBUG_MODE
    return checked_subtract(left, right);
#else
    return static_cast<T>(detail::to_unsigned(left) - detail::to_unsigned(right));
#endif
}

// Writes `left * right` to `result`. Returns false on overflow and leaves `result` unchanged.
template <Is_Integer T>
[[nodiscard]] constexpr bool try_multiply(T *result, T left, T right) noexcept {
    NOSTD_ASSERT(result != nullptr);
#if NOSTD_HAS_BUILTIN(__builtin_mul_overflow)
    T product = {};
    if (__builtin_mul_overflow(left, right, &product)) [[unlikely]] {
        return false;
    }
    *result = product;
    return true;
#else
    if (detail::multiply_overflows(left, right)) [[unlikely]] {
        return false;
    }
    *result = static_cast<T>(left * right);
    return true;
#endif
}

// Panics when the product is not representable.
template <Is_Integer T>
[[nodiscard]] constexpr T checked_multiply(T left, T right) noexcept {
    T result = {};
    if (!try_multiply(&result, left, right)) [[unlikely]] {
        NOSTD_ASSERT(false, "Integer multiply overflow: % * %!", left, right);
        NOSTD_PANIC("Integer multiply overflow!");
    }
    return result;
}

// Product. Panics on overflow when NOSTD_DEBUG_MODE is set. Otherwise wraps.
template <Is_Integer T>
[[nodiscard]] constexpr T multiply(T left, T right) noexcept {
#if NOSTD_DEBUG_MODE
    return checked_multiply(left, right);
#else
    return detail::wrap_multiply(left, right);
#endif
}

// Writes `left / right` to `result`. Returns false on overflow or a zero divisor and leaves `result` unchanged.
template <Is_Integer T>
[[nodiscard]] constexpr bool try_divide(T *result, T left, T right) noexcept {
    NOSTD_ASSERT(result != nullptr);
    if (detail::division_overflows(left, right)) [[unlikely]] {
        return false;
    }
    *result = static_cast<T>(left / right);
    return true;
}

// Panics on a zero divisor, and when the quotient is not representable.
template <Is_Integer T>
[[nodiscard]] constexpr T checked_divide(T left, T right) noexcept {
    T result = {};
    if (right == 0) [[unlikely]] {
        NOSTD_ASSERT(false, "Integer divide by zero: % / %!", left, right);
        NOSTD_PANIC("Integer divide by zero!");
    } else if (!try_divide(&result, left, right)) [[unlikely]] {
        NOSTD_ASSERT(false, "Integer divide overflow: % / %!", left, right);
        NOSTD_PANIC("Integer divide overflow!");
    }
    return result;
}

// Quotient. In debug mode, panics on a zero divisor or an unrepresentable quotient. Otherwise divides.
template <Is_Integer T>
[[nodiscard]] constexpr T divide(T left, T right) noexcept {
#if NOSTD_DEBUG_MODE
    return checked_divide(left, right);
#else
    return static_cast<T>(left / right);
#endif
}

// Writes the remainder of `left / right` to `result`. Returns false on overflow or a zero divisor and leaves
// `result` unchanged.
template <Is_Integer T>
[[nodiscard]] constexpr bool try_modulo(T *result, T left, T right) noexcept {
    NOSTD_ASSERT(result != nullptr);
    if (detail::division_overflows(left, right)) [[unlikely]] {
        return false;
    }
    *result = static_cast<T>(left % right);
    return true;
}

// Panics on a zero divisor, and when the remainder is not representable.
template <Is_Integer T>
[[nodiscard]] constexpr T checked_modulo(T left, T right) noexcept {
    T result = {};
    if (right == 0) [[unlikely]] {
        NOSTD_ASSERT(false, "Integer remainder by zero: % rem %!", left, right);
        NOSTD_PANIC("Integer remainder by zero!");
    } else if (!try_modulo(&result, left, right)) [[unlikely]] {
        NOSTD_ASSERT(false, "Integer remainder overflow: % rem %!", left, right);
        NOSTD_PANIC("Integer remainder overflow!");
    }
    return result;
}

// Remainder. In debug mode, panics on a zero divisor or an unrepresentable remainder. Otherwise takes the remainder.
template <Is_Integer T>
[[nodiscard]] constexpr T modulo(T left, T right) noexcept {
#if NOSTD_DEBUG_MODE
    return checked_modulo(left, right);
#else
    return static_cast<T>(left % right);
#endif
}

// Writes the negation of `value` to `result`. Returns false when it is not representable and leaves `result`
// unchanged.
template <Is_Integer T>
[[nodiscard]] constexpr bool try_negate(T *result, T value) noexcept {
    NOSTD_ASSERT(result != nullptr);
#if NOSTD_HAS_BUILTIN(__builtin_sub_overflow)
    T negated = {};
    if (__builtin_sub_overflow(T{0}, value, &negated)) [[unlikely]] {
        return false;
    }
    *result = negated;
    return true;
#else
    if (detail::negate_overflows(value)) [[unlikely]] {
        return false;
    }
    if constexpr (Is_Unsigned_Integer<T>) {
        *result = T{0};
    } else {
        *result = static_cast<T>(-value);
    }
    return true;
#endif
}

// Panics when the negation is not representable.
template <Is_Integer T>
[[nodiscard]] constexpr T checked_negate(T value) noexcept {
    T result = {};
    if (!try_negate(&result, value)) [[unlikely]] {
        NOSTD_ASSERT(false, "Integer negate overflow: %!", value);
        NOSTD_PANIC("Integer negate overflow!");
    }
    return result;
}

// Negation. Panics on overflow when NOSTD_DEBUG_MODE is set. Otherwise wraps.
template <Is_Integer T>
[[nodiscard]] constexpr T negate(T value) noexcept {
#if NOSTD_DEBUG_MODE
    return checked_negate(value);
#else
    const auto bits = detail::to_unsigned(value);
    return static_cast<T>(decltype(bits){0} - bits);
#endif
}

} // namespace nostd
