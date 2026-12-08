#pragma once

#include <nostd/assert.hpp>
#include <nostd/bit.hpp>
#include <nostd/meta.hpp>
#include <nostd/platform.hpp>
#include <nostd/types.hpp>

#if defined(_MSC_VER) && !defined(__clang__)
#include <intrin.h>
#endif

namespace nostd {

enum class Memory_Order : u8 {
    RELAXED,
    ACQUIRE,
    RELEASE,
    ACQ_REL,
    SEQ_CST,
};

namespace detail {

[[nodiscard]] constexpr Memory_Order load_side(Memory_Order order) noexcept {
    if (order == Memory_Order::RELEASE) return Memory_Order::RELAXED;
    if (order == Memory_Order::ACQ_REL) return Memory_Order::ACQUIRE;
    return order;
}

[[nodiscard]] constexpr Memory_Order combine_orders(Memory_Order success, Memory_Order failure) noexcept {
    failure = load_side(failure);
    if (success == Memory_Order::SEQ_CST || failure == Memory_Order::SEQ_CST) return Memory_Order::SEQ_CST;

    const bool acquire = success == Memory_Order::ACQUIRE || success == Memory_Order::ACQ_REL ||
            failure == Memory_Order::ACQUIRE;
    const bool release = success == Memory_Order::RELEASE || success == Memory_Order::ACQ_REL;
    if (acquire && release) return Memory_Order::ACQ_REL;
    if (acquire) return Memory_Order::ACQUIRE;
    if (release) return Memory_Order::RELEASE;
    return Memory_Order::RELAXED;
}

template <typename T>
[[nodiscard]] constexpr T negate_bits(T value) noexcept {
    if constexpr (sizeof(T) == 1) {
        return static_cast<T>(static_cast<u8>(0 - static_cast<u8>(value)));
    } else if constexpr (sizeof(T) == 2) {
        return static_cast<T>(static_cast<u16>(0 - static_cast<u16>(value)));
    } else if constexpr (sizeof(T) == 4) {
        return static_cast<T>(static_cast<u32>(0 - static_cast<u32>(value)));
    } else {
        return static_cast<T>(static_cast<u64>(0 - static_cast<u64>(value)));
    }
}

template <typename T>
void assert_atomic_object(const T *value) noexcept {
    NOSTD_ASSERT(value != nullptr);
    NOSTD_ASSERT(reinterpret_cast<uptr>(value) % sizeof(T) == 0);
}

#if defined(__clang__) || defined(__GNUC__)

[[nodiscard]] constexpr int gcc_order(Memory_Order order) noexcept {
    switch (order) {
        using enum Memory_Order;
        case RELAXED: return __ATOMIC_RELAXED;
        case ACQUIRE: return __ATOMIC_ACQUIRE;
        case RELEASE: return __ATOMIC_RELEASE;
        case ACQ_REL: return __ATOMIC_ACQ_REL;
        case SEQ_CST: return __ATOMIC_SEQ_CST;
    }
    return __ATOMIC_SEQ_CST;
}

template <typename T>
[[nodiscard]] T integer_load(T *value, Memory_Order order) noexcept {
    return __atomic_load_n(value, gcc_order(order));
}

template <typename T>
void integer_store(T *value, T desired, Memory_Order order) noexcept {
    __atomic_store_n(value, desired, gcc_order(order));
}

template <typename T>
[[nodiscard]] T integer_exchange(T *value, T desired, Memory_Order order) noexcept {
    return __atomic_exchange_n(value, desired, gcc_order(order));
}

template <typename T>
[[nodiscard]] bool integer_compare_exchange(
        T *value,
        T *expected,
        T desired,
        Memory_Order success,
        Memory_Order failure,
        bool weak) noexcept {
    return __atomic_compare_exchange_n(
            value,
            expected,
            desired,
            weak,
            gcc_order(success),
            gcc_order(failure));
}

template <typename T>
[[nodiscard]] T integer_fetch_add(T *value, T addend, Memory_Order order) noexcept {
    return __atomic_fetch_add(value, addend, gcc_order(order));
}

template <typename T>
[[nodiscard]] T integer_fetch_sub(T *value, T subtrahend, Memory_Order order) noexcept {
    return __atomic_fetch_sub(value, subtrahend, gcc_order(order));
}

template <typename T>
[[nodiscard]] T integer_fetch_and(T *value, T mask, Memory_Order order) noexcept {
    return __atomic_fetch_and(value, mask, gcc_order(order));
}

template <typename T>
[[nodiscard]] T integer_fetch_or(T *value, T mask, Memory_Order order) noexcept {
    return __atomic_fetch_or(value, mask, gcc_order(order));
}

template <typename T>
[[nodiscard]] T integer_fetch_xor(T *value, T mask, Memory_Order order) noexcept {
    return __atomic_fetch_xor(value, mask, gcc_order(order));
}

#elif defined(_MSC_VER)

#if defined(_M_ARM) || defined(_M_ARM64) || defined(_M_ARM64EC)
#define NOSTD_MSVC_ORDERED(order, function, ...)                             \
    ((order) == Memory_Order::RELAXED        ? function##_nf(__VA_ARGS__)    \
            : (order) == Memory_Order::ACQUIRE ? function##_acq(__VA_ARGS__) \
            : (order) == Memory_Order::RELEASE ? function##_rel(__VA_ARGS__) \
                                               : function(__VA_ARGS__))
#else
#define NOSTD_MSVC_ORDERED(order, function, ...) ((void)(order), function(__VA_ARGS__))
#endif

#ifdef _M_IX86
template <typename T>
[[nodiscard]] volatile long long *x86_atomic64_pointer(T *value) noexcept {
    NOSTD_ASSERT(reinterpret_cast<uptr>(value) % 8 == 0, "64-bit atomics require 8-byte alignment!");
    return reinterpret_cast<volatile long long *>(value);
}

template <typename T, typename Update>
[[nodiscard]] T x86_atomic64_update(T *value, Update update) noexcept {
    auto *pointer = x86_atomic64_pointer(value);
    s64 previous  = _InterlockedCompareExchange64(pointer, 0, 0);
    while (true) {
        const s64 desired  = static_cast<s64>(update(static_cast<u64>(previous)));
        const s64 observed = _InterlockedCompareExchange64(pointer, desired, previous);
        if (observed == previous) return static_cast<T>(previous);
        previous = observed;
    }
}
#endif

template <typename T>
[[nodiscard]] T plain_load(const T *value) noexcept {
    if constexpr (sizeof(T) == 1) {
        return static_cast<T>(__iso_volatile_load8(reinterpret_cast<const volatile __int8 *>(value)));
    } else if constexpr (sizeof(T) == 2) {
        return static_cast<T>(__iso_volatile_load16(reinterpret_cast<const volatile __int16 *>(value)));
    } else if constexpr (sizeof(T) == 4) {
        return static_cast<T>(__iso_volatile_load32(reinterpret_cast<const volatile __int32 *>(value)));
    } else {
        return static_cast<T>(__iso_volatile_load64(reinterpret_cast<const volatile __int64 *>(value)));
    }
}

template <typename T>
void plain_store(T *value, T desired) noexcept {
    if constexpr (sizeof(T) == 1) {
        __iso_volatile_store8(reinterpret_cast<volatile __int8 *>(value), static_cast<__int8>(desired));
    } else if constexpr (sizeof(T) == 2) {
        __iso_volatile_store16(reinterpret_cast<volatile __int16 *>(value), static_cast<__int16>(desired));
    } else if constexpr (sizeof(T) == 4) {
        __iso_volatile_store32(reinterpret_cast<volatile __int32 *>(value), static_cast<__int32>(desired));
    } else {
        __iso_volatile_store64(reinterpret_cast<volatile __int64 *>(value), static_cast<__int64>(desired));
    }
}

template <typename T>
[[nodiscard]] T cas_load(T *value, Memory_Order order) noexcept {
    if constexpr (sizeof(T) == 1) {
        auto *pointer = reinterpret_cast<volatile char *>(value);
        return static_cast<T>(NOSTD_MSVC_ORDERED(order, _InterlockedCompareExchange8, pointer, 0, 0));
    } else if constexpr (sizeof(T) == 2) {
        auto *pointer = reinterpret_cast<volatile short *>(value);
        return static_cast<T>(NOSTD_MSVC_ORDERED(order, _InterlockedCompareExchange16, pointer, 0, 0));
    } else if constexpr (sizeof(T) == 4) {
        auto *pointer = reinterpret_cast<volatile long *>(value);
        return static_cast<T>(NOSTD_MSVC_ORDERED(order, _InterlockedCompareExchange, pointer, 0, 0));
    } else {
#ifdef _M_IX86
        auto *pointer = x86_atomic64_pointer(value);
#else
        auto *pointer = reinterpret_cast<volatile long long *>(value);
#endif
        return static_cast<T>(NOSTD_MSVC_ORDERED(order, _InterlockedCompareExchange64, pointer, 0, 0));
    }
}

template <typename T>
[[nodiscard]] T integer_load(T *value, Memory_Order order) noexcept {
#if !defined(_M_ARM) && !defined(_M_ARM64) && !defined(_M_ARM64EC)
    if ((order == Memory_Order::RELAXED || order == Memory_Order::ACQUIRE) && sizeof(T) <= sizeof(void *)) {
        return plain_load(value);
    }
#else
    (void)order;
#endif
    return cas_load(value, order);
}

template <typename T>
void integer_store(T *value, T desired, Memory_Order order) noexcept {
#if !defined(_M_ARM) && !defined(_M_ARM64) && !defined(_M_ARM64EC)
    if ((order == Memory_Order::RELAXED || order == Memory_Order::RELEASE) && sizeof(T) <= sizeof(void *)) {
        plain_store(value, desired);
        return;
    }
#endif
    if constexpr (sizeof(T) == 1) {
        auto *pointer = reinterpret_cast<volatile char *>(value);
        (void)NOSTD_MSVC_ORDERED(order, _InterlockedExchange8, pointer, static_cast<char>(desired));
    } else if constexpr (sizeof(T) == 2) {
        auto *pointer = reinterpret_cast<volatile short *>(value);
        (void)NOSTD_MSVC_ORDERED(order, _InterlockedExchange16, pointer, static_cast<short>(desired));
    } else if constexpr (sizeof(T) == 4) {
        auto *pointer = reinterpret_cast<volatile long *>(value);
        (void)NOSTD_MSVC_ORDERED(order, _InterlockedExchange, pointer, static_cast<long>(desired));
    } else {
#ifdef _M_IX86
        (void)x86_atomic64_update(value, [desired](u64) noexcept { return static_cast<u64>(desired); });
#else
        auto *pointer = reinterpret_cast<volatile long long *>(value);
        (void)NOSTD_MSVC_ORDERED(order, _InterlockedExchange64, pointer, static_cast<long long>(desired));
#endif
    }
}

template <typename T>
[[nodiscard]] T integer_exchange(T *value, T desired, Memory_Order order) noexcept {
    if constexpr (sizeof(T) == 1) {
        auto *pointer = reinterpret_cast<volatile char *>(value);
        return static_cast<T>(NOSTD_MSVC_ORDERED(order, _InterlockedExchange8, pointer, static_cast<char>(desired)));
    } else if constexpr (sizeof(T) == 2) {
        auto *pointer = reinterpret_cast<volatile short *>(value);
        return static_cast<T>(NOSTD_MSVC_ORDERED(order, _InterlockedExchange16, pointer, static_cast<short>(desired)));
    } else if constexpr (sizeof(T) == 4) {
        auto *pointer = reinterpret_cast<volatile long *>(value);
        return static_cast<T>(NOSTD_MSVC_ORDERED(order, _InterlockedExchange, pointer, static_cast<long>(desired)));
    } else {
#ifdef _M_IX86
        return x86_atomic64_update(value, [desired](u64) noexcept { return static_cast<u64>(desired); });
#else
        auto *pointer = reinterpret_cast<volatile long long *>(value);
        return static_cast<T>(
                NOSTD_MSVC_ORDERED(order, _InterlockedExchange64, pointer, static_cast<long long>(desired)));
#endif
    }
}

template <typename T>
[[nodiscard]] bool integer_compare_exchange(
        T *value,
        T *expected,
        T desired,
        Memory_Order success,
        Memory_Order failure,
        [[maybe_unused]] bool weak) noexcept {
    const Memory_Order order = combine_orders(success, failure);
    T observed{};
    if constexpr (sizeof(T) == 1) {
        auto *pointer = reinterpret_cast<volatile char *>(value);
        observed      = static_cast<T>(NOSTD_MSVC_ORDERED(
                order,
                _InterlockedCompareExchange8,
                pointer,
                static_cast<char>(desired),
                static_cast<char>(*expected)));
    } else if constexpr (sizeof(T) == 2) {
        auto *pointer = reinterpret_cast<volatile short *>(value);
        observed      = static_cast<T>(NOSTD_MSVC_ORDERED(
                order,
                _InterlockedCompareExchange16,
                pointer,
                static_cast<short>(desired),
                static_cast<short>(*expected)));
    } else if constexpr (sizeof(T) == 4) {
        auto *pointer = reinterpret_cast<volatile long *>(value);
        observed      = static_cast<T>(NOSTD_MSVC_ORDERED(
                order,
                _InterlockedCompareExchange,
                pointer,
                static_cast<long>(desired),
                static_cast<long>(*expected)));
    } else {
#ifdef _M_IX86
        auto *pointer = x86_atomic64_pointer(value);
#else
        auto *pointer = reinterpret_cast<volatile long long *>(value);
#endif
        observed = static_cast<T>(NOSTD_MSVC_ORDERED(
                order,
                _InterlockedCompareExchange64,
                pointer,
                static_cast<long long>(desired),
                static_cast<long long>(*expected)));
    }
    if (observed == *expected) return true;
    *expected = observed;
    return false;
}

template <typename T>
[[nodiscard]] T integer_fetch_add(T *value, T addend, Memory_Order order) noexcept {
    if constexpr (sizeof(T) == 1) {
        auto *pointer = reinterpret_cast<volatile char *>(value);
        return static_cast<T>(NOSTD_MSVC_ORDERED(order, _InterlockedExchangeAdd8, pointer, static_cast<char>(addend)));
    } else if constexpr (sizeof(T) == 2) {
        auto *pointer = reinterpret_cast<volatile short *>(value);
        return static_cast<T>(NOSTD_MSVC_ORDERED(order, _InterlockedExchangeAdd16, pointer, static_cast<short>(addend)));
    } else if constexpr (sizeof(T) == 4) {
        auto *pointer = reinterpret_cast<volatile long *>(value);
        return static_cast<T>(NOSTD_MSVC_ORDERED(order, _InterlockedExchangeAdd, pointer, static_cast<long>(addend)));
    } else {
#ifdef _M_IX86
        return x86_atomic64_update(value, [addend](u64 old) noexcept { return old + static_cast<u64>(addend); });
#else
        auto *pointer = reinterpret_cast<volatile long long *>(value);
        return static_cast<T>(
                NOSTD_MSVC_ORDERED(order, _InterlockedExchangeAdd64, pointer, static_cast<long long>(addend)));
#endif
    }
}

template <typename T>
[[nodiscard]] T integer_fetch_and(T *value, T mask, Memory_Order order) noexcept {
    if constexpr (sizeof(T) == 1) {
        auto *pointer = reinterpret_cast<volatile char *>(value);
        return static_cast<T>(NOSTD_MSVC_ORDERED(order, _InterlockedAnd8, pointer, static_cast<char>(mask)));
    } else if constexpr (sizeof(T) == 2) {
        auto *pointer = reinterpret_cast<volatile short *>(value);
        return static_cast<T>(NOSTD_MSVC_ORDERED(order, _InterlockedAnd16, pointer, static_cast<short>(mask)));
    } else if constexpr (sizeof(T) == 4) {
        auto *pointer = reinterpret_cast<volatile long *>(value);
        return static_cast<T>(NOSTD_MSVC_ORDERED(order, _InterlockedAnd, pointer, static_cast<long>(mask)));
    } else {
#ifdef _M_IX86
        return x86_atomic64_update(value, [mask](u64 old) noexcept { return old & static_cast<u64>(mask); });
#else
        auto *pointer = reinterpret_cast<volatile long long *>(value);
        return static_cast<T>(NOSTD_MSVC_ORDERED(order, _InterlockedAnd64, pointer, static_cast<long long>(mask)));
#endif
    }
}

template <typename T>
[[nodiscard]] T integer_fetch_or(T *value, T mask, Memory_Order order) noexcept {
    if constexpr (sizeof(T) == 1) {
        auto *pointer = reinterpret_cast<volatile char *>(value);
        return static_cast<T>(NOSTD_MSVC_ORDERED(order, _InterlockedOr8, pointer, static_cast<char>(mask)));
    } else if constexpr (sizeof(T) == 2) {
        auto *pointer = reinterpret_cast<volatile short *>(value);
        return static_cast<T>(NOSTD_MSVC_ORDERED(order, _InterlockedOr16, pointer, static_cast<short>(mask)));
    } else if constexpr (sizeof(T) == 4) {
        auto *pointer = reinterpret_cast<volatile long *>(value);
        return static_cast<T>(NOSTD_MSVC_ORDERED(order, _InterlockedOr, pointer, static_cast<long>(mask)));
    } else {
#ifdef _M_IX86
        return x86_atomic64_update(value, [mask](u64 old) noexcept { return old | static_cast<u64>(mask); });
#else
        auto *pointer = reinterpret_cast<volatile long long *>(value);
        return static_cast<T>(NOSTD_MSVC_ORDERED(order, _InterlockedOr64, pointer, static_cast<long long>(mask)));
#endif
    }
}

template <typename T>
[[nodiscard]] T integer_fetch_xor(T *value, T mask, Memory_Order order) noexcept {
    if constexpr (sizeof(T) == 1) {
        auto *pointer = reinterpret_cast<volatile char *>(value);
        return static_cast<T>(NOSTD_MSVC_ORDERED(order, _InterlockedXor8, pointer, static_cast<char>(mask)));
    } else if constexpr (sizeof(T) == 2) {
        auto *pointer = reinterpret_cast<volatile short *>(value);
        return static_cast<T>(NOSTD_MSVC_ORDERED(order, _InterlockedXor16, pointer, static_cast<short>(mask)));
    } else if constexpr (sizeof(T) == 4) {
        auto *pointer = reinterpret_cast<volatile long *>(value);
        return static_cast<T>(NOSTD_MSVC_ORDERED(order, _InterlockedXor, pointer, static_cast<long>(mask)));
    } else {
#ifdef _M_IX86
        return x86_atomic64_update(value, [mask](u64 old) noexcept { return old ^ static_cast<u64>(mask); });
#else
        auto *pointer = reinterpret_cast<volatile long long *>(value);
        return static_cast<T>(NOSTD_MSVC_ORDERED(order, _InterlockedXor64, pointer, static_cast<long long>(mask)));
#endif
    }
}

#undef NOSTD_MSVC_ORDERED

#else
#error nostd atomics have no backend for this compiler
#endif

} // namespace detail

// On MSVC x86, 64-bit atomic operands must be 8-byte aligned.
template <Is_Integer T>
[[nodiscard]] T atomic_load(T *value, Memory_Order order = Memory_Order::SEQ_CST) noexcept {
    detail::assert_atomic_object(value);
    return detail::integer_load(value, order);
}

template <Is_Integer T>
void atomic_store(T *value, T desired, Memory_Order order = Memory_Order::SEQ_CST) noexcept {
    detail::assert_atomic_object(value);
    detail::integer_store(value, desired, order);
}

template <Is_Integer T>
[[nodiscard]] T atomic_exchange(T *value, T desired, Memory_Order order = Memory_Order::SEQ_CST) noexcept {
    detail::assert_atomic_object(value);
    return detail::integer_exchange(value, desired, order);
}

template <Is_Integer T>
[[nodiscard]] bool atomic_compare_exchange(
        T *value,
        T *expected,
        T desired,
        Memory_Order success = Memory_Order::SEQ_CST,
        Memory_Order failure = Memory_Order::SEQ_CST) noexcept {
    detail::assert_atomic_object(value);
    NOSTD_ASSERT(expected != nullptr);
    NOSTD_ASSERT(failure != Memory_Order::RELEASE && failure != Memory_Order::ACQ_REL);
    return detail::integer_compare_exchange(value, expected, desired, success, detail::load_side(failure), false);
}

template <Is_Integer T>
[[nodiscard]] bool atomic_compare_exchange_weak(
        T *value,
        T *expected,
        T desired,
        Memory_Order success = Memory_Order::SEQ_CST,
        Memory_Order failure = Memory_Order::SEQ_CST) noexcept {
    detail::assert_atomic_object(value);
    NOSTD_ASSERT(expected != nullptr);
    NOSTD_ASSERT(failure != Memory_Order::RELEASE && failure != Memory_Order::ACQ_REL);
    return detail::integer_compare_exchange(value, expected, desired, success, detail::load_side(failure), true);
}

template <Is_Integer T>
[[nodiscard]] T atomic_add(T *value, T addend, Memory_Order order = Memory_Order::SEQ_CST) noexcept {
    detail::assert_atomic_object(value);
    return detail::integer_fetch_add(value, addend, order);
}

template <Is_Integer T>
[[nodiscard]] T atomic_sub(T *value, T subtrahend, Memory_Order order = Memory_Order::SEQ_CST) noexcept {
    detail::assert_atomic_object(value);
#if defined(__clang__) || defined(__GNUC__)
    return detail::integer_fetch_sub(value, subtrahend, order);
#else
    return detail::integer_fetch_add(value, detail::negate_bits(subtrahend), order);
#endif
}

template <Is_Integer T>
[[nodiscard]] T atomic_and(T *value, T mask, Memory_Order order = Memory_Order::SEQ_CST) noexcept {
    detail::assert_atomic_object(value);
    return detail::integer_fetch_and(value, mask, order);
}

template <Is_Integer T>
[[nodiscard]] T atomic_or(T *value, T mask, Memory_Order order = Memory_Order::SEQ_CST) noexcept {
    detail::assert_atomic_object(value);
    return detail::integer_fetch_or(value, mask, order);
}

template <Is_Integer T>
[[nodiscard]] T atomic_xor(T *value, T mask, Memory_Order order = Memory_Order::SEQ_CST) noexcept {
    detail::assert_atomic_object(value);
    return detail::integer_fetch_xor(value, mask, order);
}

template <Is_Pointer T>
[[nodiscard]] T atomic_load(T *value, Memory_Order order = Memory_Order::SEQ_CST) noexcept {
    static_assert(sizeof(T) == sizeof(uptr), "Atomic pointers must fit in uptr!");
    return reinterpret_cast<T>(atomic_load(reinterpret_cast<uptr *>(value), order));
}

template <Is_Pointer T>
void atomic_store(T *value, Identity<T> desired, Memory_Order order = Memory_Order::SEQ_CST) noexcept {
    static_assert(sizeof(T) == sizeof(uptr), "Atomic pointers must fit in uptr!");
    atomic_store(reinterpret_cast<uptr *>(value), reinterpret_cast<uptr>(desired), order);
}

template <Is_Pointer T>
[[nodiscard]] T atomic_exchange(T *value, Identity<T> desired, Memory_Order order = Memory_Order::SEQ_CST) noexcept {
    static_assert(sizeof(T) == sizeof(uptr), "Atomic pointers must fit in uptr!");
    return reinterpret_cast<T>(atomic_exchange(reinterpret_cast<uptr *>(value), reinterpret_cast<uptr>(desired), order));
}

template <Is_Pointer T>
[[nodiscard]] bool atomic_compare_exchange(
        T *value,
        T *expected,
        Identity<T> desired,
        Memory_Order success = Memory_Order::SEQ_CST,
        Memory_Order failure = Memory_Order::SEQ_CST) noexcept {
    static_assert(sizeof(T) == sizeof(uptr), "Atomic pointers must fit in uptr!");
    NOSTD_ASSERT(expected != nullptr);
    uptr bits = reinterpret_cast<uptr>(*expected);
    const bool exchanged = atomic_compare_exchange(
            reinterpret_cast<uptr *>(value), &bits, reinterpret_cast<uptr>(desired), success, failure);
    if (!exchanged) *expected = reinterpret_cast<T>(bits);
    return exchanged;
}

template <Is_Pointer T>
[[nodiscard]] bool atomic_compare_exchange_weak(
        T *value,
        T *expected,
        Identity<T> desired,
        Memory_Order success = Memory_Order::SEQ_CST,
        Memory_Order failure = Memory_Order::SEQ_CST) noexcept {
    static_assert(sizeof(T) == sizeof(uptr), "Atomic pointers must fit in uptr!");
    NOSTD_ASSERT(expected != nullptr);
    uptr bits = reinterpret_cast<uptr>(*expected);
    const bool exchanged = atomic_compare_exchange_weak(
            reinterpret_cast<uptr *>(value), &bits, reinterpret_cast<uptr>(desired), success, failure);
    if (!exchanged) *expected = reinterpret_cast<T>(bits);
    return exchanged;
}

template <Is_Pointer T>
    requires requires(T pointer, sptr offset) { pointer[0]; pointer + offset; }
[[nodiscard]] T atomic_add(T *value, sptr addend, Memory_Order order = Memory_Order::SEQ_CST) noexcept {
    T expected = atomic_load(value, Memory_Order::RELAXED);
    while (true) {
        T current = expected;
        if (atomic_compare_exchange_weak(value, &expected, current + addend, order, Memory_Order::RELAXED)) {
            return current;
        }
    }
}

template <Is_Pointer T>
    requires requires(T pointer, sptr offset) { pointer[0]; pointer - offset; }
[[nodiscard]] T atomic_sub(T *value, sptr subtrahend, Memory_Order order = Memory_Order::SEQ_CST) noexcept {
    T expected = atomic_load(value, Memory_Order::RELAXED);
    while (true) {
        T current = expected;
        if (atomic_compare_exchange_weak(value, &expected, current - subtrahend, order, Memory_Order::RELAXED)) {
            return current;
        }
    }
}

[[nodiscard]] inline bool atomic_load(bool *value, Memory_Order order = Memory_Order::SEQ_CST) noexcept {
    return atomic_load(reinterpret_cast<u8 *>(value), order) != 0;
}

inline void atomic_store(bool *value, bool desired, Memory_Order order = Memory_Order::SEQ_CST) noexcept {
    atomic_store(reinterpret_cast<u8 *>(value), static_cast<u8>(desired ? 1 : 0), order);
}

[[nodiscard]] inline bool atomic_exchange(bool *value, bool desired, Memory_Order order = Memory_Order::SEQ_CST) noexcept {
    return atomic_exchange(reinterpret_cast<u8 *>(value), static_cast<u8>(desired ? 1 : 0), order) != 0;
}

[[nodiscard]] inline bool atomic_compare_exchange(
        bool *value,
        bool *expected,
        bool desired,
        Memory_Order success = Memory_Order::SEQ_CST,
        Memory_Order failure = Memory_Order::SEQ_CST) noexcept {
    NOSTD_ASSERT(expected != nullptr);

    u8 bits = static_cast<u8>(*expected ? 1 : 0);
    const bool exchanged = atomic_compare_exchange(
            reinterpret_cast<u8 *>(value),
            &bits,
            static_cast<u8>(desired ? 1 : 0),
            success,
            failure);
    if (!exchanged) *expected = bits != 0;
    return exchanged;
}

[[nodiscard]] inline bool atomic_compare_exchange_weak(
        bool *value,
        bool *expected,
        bool desired,
        Memory_Order success = Memory_Order::SEQ_CST,
        Memory_Order failure = Memory_Order::SEQ_CST) noexcept {
    NOSTD_ASSERT(expected != nullptr);

    u8 bits = static_cast<u8>(*expected ? 1 : 0);
    const bool exchanged = atomic_compare_exchange_weak(
            reinterpret_cast<u8 *>(value),
            &bits,
            static_cast<u8>(desired ? 1 : 0),
            success,
            failure);
    if (!exchanged) *expected = bits != 0;
    return exchanged;
}

[[nodiscard]] inline f32 atomic_load(f32 *value, Memory_Order order = Memory_Order::SEQ_CST) noexcept {
    return bit_cast<f32>(atomic_load(reinterpret_cast<u32 *>(value), order));
}

inline void atomic_store(f32 *value, f32 desired, Memory_Order order = Memory_Order::SEQ_CST) noexcept {
    atomic_store(reinterpret_cast<u32 *>(value), bit_cast<u32>(desired), order);
}

[[nodiscard]] inline f32 atomic_exchange(f32 *value, f32 desired, Memory_Order order = Memory_Order::SEQ_CST) noexcept {
    return bit_cast<f32>(atomic_exchange(reinterpret_cast<u32 *>(value), bit_cast<u32>(desired), order));
}

[[nodiscard]] inline bool atomic_compare_exchange(
        f32 *value,
        f32 *expected,
        f32 desired,
        Memory_Order success = Memory_Order::SEQ_CST,
        Memory_Order failure = Memory_Order::SEQ_CST) noexcept {
    NOSTD_ASSERT(expected != nullptr);

    u32 bits = bit_cast<u32>(*expected);
    const bool exchanged = atomic_compare_exchange(
            reinterpret_cast<u32 *>(value),
            &bits,
            bit_cast<u32>(desired),
            success,
            failure);
    if (!exchanged) *expected = bit_cast<f32>(bits);
    return exchanged;
}

[[nodiscard]] inline bool atomic_compare_exchange_weak(
        f32 *value,
        f32 *expected,
        f32 desired,
        Memory_Order success = Memory_Order::SEQ_CST,
        Memory_Order failure = Memory_Order::SEQ_CST) noexcept {
    NOSTD_ASSERT(expected != nullptr);

    u32 bits = bit_cast<u32>(*expected);
    const bool exchanged = atomic_compare_exchange_weak(
            reinterpret_cast<u32 *>(value),
            &bits,
            bit_cast<u32>(desired),
            success,
            failure);
    if (!exchanged) *expected = bit_cast<f32>(bits);
    return exchanged;
}

[[nodiscard]] inline f32 atomic_add(f32 *value, f32 addend, Memory_Order order = Memory_Order::SEQ_CST) noexcept {
    NOSTD_ASSERT(value != nullptr);

    u32 expected = atomic_load(reinterpret_cast<u32 *>(value), Memory_Order::RELAXED);
    while (true) {
        const f32 current = bit_cast<f32>(expected);
        const u32 desired = bit_cast<u32>(current + addend);
        if (atomic_compare_exchange(reinterpret_cast<u32 *>(value), &expected, desired, order, Memory_Order::RELAXED)) {
            return current;
        }
    }
}

[[nodiscard]] inline f32 atomic_sub(f32 *value, f32 subtrahend, Memory_Order order = Memory_Order::SEQ_CST) noexcept {
    return atomic_add(value, -subtrahend, order);
}

[[nodiscard]] inline f64 atomic_load(f64 *value, Memory_Order order = Memory_Order::SEQ_CST) noexcept {
    return bit_cast<f64>(atomic_load(reinterpret_cast<u64 *>(value), order));
}

inline void atomic_store(f64 *value, f64 desired, Memory_Order order = Memory_Order::SEQ_CST) noexcept {
    atomic_store(reinterpret_cast<u64 *>(value), bit_cast<u64>(desired), order);
}

[[nodiscard]] inline f64 atomic_exchange(f64 *value, f64 desired, Memory_Order order = Memory_Order::SEQ_CST) noexcept {
    return bit_cast<f64>(atomic_exchange(reinterpret_cast<u64 *>(value), bit_cast<u64>(desired), order));
}

[[nodiscard]] inline bool atomic_compare_exchange(
        f64 *value,
        f64 *expected,
        f64 desired,
        Memory_Order success = Memory_Order::SEQ_CST,
        Memory_Order failure = Memory_Order::SEQ_CST) noexcept {
    NOSTD_ASSERT(expected != nullptr);

    u64 bits = bit_cast<u64>(*expected);
    const bool exchanged = atomic_compare_exchange(
            reinterpret_cast<u64 *>(value),
            &bits,
            bit_cast<u64>(desired),
            success,
            failure);
    if (!exchanged) *expected = bit_cast<f64>(bits);
    return exchanged;
}

[[nodiscard]] inline bool atomic_compare_exchange_weak(
        f64 *value,
        f64 *expected,
        f64 desired,
        Memory_Order success = Memory_Order::SEQ_CST,
        Memory_Order failure = Memory_Order::SEQ_CST) noexcept {
    NOSTD_ASSERT(expected != nullptr);

    u64 bits = bit_cast<u64>(*expected);
    const bool exchanged = atomic_compare_exchange_weak(
            reinterpret_cast<u64 *>(value),
            &bits,
            bit_cast<u64>(desired),
            success,
            failure);
    if (!exchanged) *expected = bit_cast<f64>(bits);
    return exchanged;
}

[[nodiscard]] inline f64 atomic_add(f64 *value, f64 addend, Memory_Order order = Memory_Order::SEQ_CST) noexcept {
    NOSTD_ASSERT(value != nullptr);

    u64 expected = atomic_load(reinterpret_cast<u64 *>(value), Memory_Order::RELAXED);
    while (true) {
        const f64 current = bit_cast<f64>(expected);
        const u64 desired = bit_cast<u64>(current + addend);
        if (atomic_compare_exchange(reinterpret_cast<u64 *>(value), &expected, desired, order, Memory_Order::RELAXED)) {
            return current;
        }
    }
}

[[nodiscard]] inline f64 atomic_sub(f64 *value, f64 subtrahend, Memory_Order order = Memory_Order::SEQ_CST) noexcept {
    return atomic_add(value, -subtrahend, order);
}

} // namespace nostd
