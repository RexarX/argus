#pragma once

#include <nostd/assert.hpp>
#include <nostd/compiler.hpp>
#include <nostd/types.hpp>

#if !NOSTD_HAS_BUILTIN(__builtin_memcpy) || !NOSTD_HAS_BUILTIN(__builtin_memmove) || !NOSTD_HAS_BUILTIN(__builtin_memset)
#include <string.h>
#endif

#ifdef __SANITIZE_ADDRESS__
#define NOSTD_ADDRESS_SANITIZER 1
#elif defined(__has_feature)
#if __has_feature(address_sanitizer)
#define NOSTD_ADDRESS_SANITIZER 1
#endif
#endif

#ifdef NOSTD_ADDRESS_SANITIZER
#include <sanitizer/asan_interface.h>
#endif

namespace nostd {

inline constexpr usize DEFAULT_ALIGNMENT = 16;

// Byte pattern written by fill_poison so stale reads stand out.
inline constexpr u8 POISON_FILL = 0xDD;

[[nodiscard]] constexpr bool is_power_of_two(usize value) noexcept {
    return value != 0 && (value & (value - 1)) == 0;
}

// Returns USIZE_MAX when `value + (alignment - 1)` overflows.
[[nodiscard]] constexpr usize align_forward(usize value, usize alignment) noexcept {
    NOSTD_ASSERT(is_power_of_two(alignment), "Alignment (%) must be a power of two!", alignment);

    const usize mask = alignment - 1;
    if (value > USIZE_MAX - mask) [[unlikely]] {
        return USIZE_MAX;
    }
    return (value + mask) & ~mask;
}

// Returns null when aligning `pointer` would overflow the address space.
// Not constexpr: C++20 constant evaluation cannot cast from void *.
[[nodiscard]] inline void *align_forward(void *pointer, usize alignment) noexcept {
    NOSTD_ASSERT(pointer != nullptr);
    NOSTD_ASSERT(is_power_of_two(alignment), "Alignment (%) must be a power of two!", alignment);

    const uptr address = reinterpret_cast<uptr>(pointer);
    const uptr mask    = static_cast<uptr>(alignment - 1);
    if (address > UPTR_MAX - mask) [[unlikely]] {
        return nullptr;
    }
    return reinterpret_cast<void *>((address + mask) & ~mask);
}

[[nodiscard]] inline bool is_aligned(const void *pointer, usize alignment) noexcept {
    NOSTD_ASSERT(is_power_of_two(alignment), "Alignment (%) must be a power of two!", alignment);
    return (reinterpret_cast<uptr>(pointer) & (alignment - 1)) == 0;
}

// Writes `count * size` to `result`. Returns false on overflow and leaves `result` unchanged.
[[nodiscard]] constexpr bool multiply_sizes(usize count, usize size, usize *result) noexcept {
    NOSTD_ASSERT(result != nullptr);

#if NOSTD_HAS_BUILTIN(__builtin_mul_overflow)
    usize product = 0;
    if (__builtin_mul_overflow(count, size, &product)) [[unlikely]] {
        return false;
    }
    *result = product;
    return true;
#else
    if (count != 0 && size > USIZE_MAX / count) [[unlikely]] {
        return false;
    }
    *result = count * size;
    return true;
#endif
}

// Writes `left + right` to `result`. Returns false on overflow and leaves `result` unchanged.
[[nodiscard]] constexpr bool add_sizes(usize left, usize right, usize *result) noexcept {
    NOSTD_ASSERT(result != nullptr);

#if NOSTD_HAS_BUILTIN(__builtin_add_overflow)
    usize sum = 0;
    if (__builtin_add_overflow(left, right, &sum)) [[unlikely]] {
        return false;
    }
    *result = sum;
    return true;
#else
    if (right > USIZE_MAX - left) [[unlikely]] {
        return false;
    }
    *result = left + right;
    return true;
#endif
}

// Doubles `capacity` from `minimum` upward until it covers `required`.
[[nodiscard]] constexpr usize grow_capacity(usize capacity, usize required, usize minimum) noexcept {
    usize grown = minimum;
    if (capacity > USIZE_MAX / 2)  grown = USIZE_MAX;
    else if (capacity * 2 > grown) grown = capacity * 2;
    if (required > grown) grown = required;
    return grown;
}

// Overlapping regions are not safe. move_memory is.
inline void copy_memory(void *destination, const void *source, usize size) noexcept {
    NOSTD_ASSERT(destination != nullptr);
    NOSTD_ASSERT(source != nullptr);
    if (size == 0 || destination == source) [[unlikely]] {
        return;
    }

#if NOSTD_HAS_BUILTIN(__builtin_memcpy)
    __builtin_memcpy(destination, source, size);
#else
    memcpy(destination, source, size);
#endif
}

// Overlapping regions are safe. copy_memory is not.
inline void move_memory(void *destination, const void *source, usize size) noexcept {
    NOSTD_ASSERT(destination != nullptr);
    NOSTD_ASSERT(source != nullptr);
    if (size == 0 || destination == source) [[unlikely]] {
        return;
    }

#if NOSTD_HAS_BUILTIN(__builtin_memmove)
    __builtin_memmove(destination, source, size);
#else
    memmove(destination, source, size);
#endif
}

// True when the two byte ranges share any address. Null or empty ranges do not overlap.
// An end that would wrap the address space counts as overlap.
[[nodiscard]] inline bool ranges_overlap(
        const void *left,
        usize left_size,
        const void *right,
        usize right_size) noexcept {
    if (left == nullptr || right == nullptr || left_size == 0 || right_size == 0) return false;

    const uptr left_begin  = reinterpret_cast<uptr>(left);
    const uptr right_begin = reinterpret_cast<uptr>(right);
    if (left_begin > UPTR_MAX - left_size || right_begin > UPTR_MAX - right_size) [[unlikely]] {
        return true;
    }
    const uptr left_end  = left_begin + left_size;
    const uptr right_end = right_begin + right_size;
    return left_begin < right_end && right_begin < left_end;
}

inline void fill_memory(void *pointer, u8 value, usize size) noexcept {
    if (pointer == nullptr || size == 0) [[unlikely]] {
        return;
    }
#if NOSTD_HAS_BUILTIN(__builtin_memset)
    __builtin_memset(pointer, value, size);
#else
    memset(pointer, value, size);
#endif
}

// True when the two element ranges share an element. Null or empty ranges do not overlap.
// Compile time compares with `==` only: ordering pointers into different arrays is not constant.
template <typename T>
[[nodiscard]] constexpr bool elements_overlap(
        const T *left,
        usize left_count,
        const T *right,
        usize right_count) noexcept {
    if (left == nullptr || right == nullptr || left_count == 0 || right_count == 0) return false;
    if consteval {
        for (usize left_index = 0; left_index < left_count; left_index += 1) {
            for (usize right_index = 0; right_index < right_count; right_index += 1) {
                if (left + left_index == right + right_index) return true;
            }
        }
        return false;
    }
    NOSTD_ASSERT(left_count <= USIZE_MAX / sizeof(T), "Left count (%) is too large for element size (%)!", left_count, sizeof(T));
    NOSTD_ASSERT(right_count <= USIZE_MAX / sizeof(T), "Right count (%) is too large for element size (%)!", right_count, sizeof(T));
    return ranges_overlap(left, left_count * sizeof(T), right, right_count * sizeof(T));
}

inline void fill_poison(void *pointer, usize size) noexcept {
    fill_memory(pointer, POISON_FILL, size);
}

// Marks [pointer, pointer + size) inaccessible under AddressSanitizer. No-op otherwise.
inline void poison_memory([[maybe_unused]] void *pointer, [[maybe_unused]] usize size) noexcept {
#ifdef NOSTD_ADDRESS_SANITIZER
    if (pointer == nullptr || size == 0) [[unlikely]] {
        return;
    }
    ASAN_POISON_MEMORY_REGION(pointer, size);
#endif
}

// Marks [pointer, pointer + size) accessible again under AddressSanitizer. No-op otherwise.
inline void unpoison_memory([[maybe_unused]] void *pointer, [[maybe_unused]] usize size) noexcept {
#ifdef NOSTD_ADDRESS_SANITIZER
    if (pointer == nullptr || size == 0) [[unlikely]] {
        return;
    }
    ASAN_UNPOISON_MEMORY_REGION(pointer, size);
#endif
}

} // namespace nostd
