#pragma once

#include <nostd/algorithm.hpp>
#include <nostd/assert.hpp>
#include <nostd/checked.hpp>
#include <nostd/defer.hpp>
#include <nostd/macro.hpp>
#include <nostd/mem/common.hpp>
#include <nostd/meta.hpp>
#include <nostd/platform.hpp>
#include <nostd/types.hpp>

namespace nostd {

enum class Allocator_Mode : u8 {
    ALLOCATE,
    RESIZE,
    FREE,
    FREE_ALL,
    GET_CAPS,
};

enum class Allocator_Caps : u32 {
    NONE             = 0,
    FREE             = 1u << 0, // FREE releases the block back to the allocator.
    FREE_ALL         = 1u << 1, // FREE_ALL drops every live block at once.
    RESIZE_IN_PLACE  = 1u << 2, // RESIZE can grow or shrink the latest block without moving it.
    MULTIPLE_THREADS = 1u << 3, // Concurrent calls on this allocator are safe.
};

constexpr Allocator_Caps &operator|=(Allocator_Caps &left, Allocator_Caps right) noexcept {
    left = static_cast<Allocator_Caps>(static_cast<u32>(left) | static_cast<u32>(right));
    return left;
}

constexpr Allocator_Caps &operator&=(Allocator_Caps &left, Allocator_Caps right) noexcept {
    left = static_cast<Allocator_Caps>(static_cast<u32>(left) & static_cast<u32>(right));
    return left;
}

[[nodiscard]] constexpr Allocator_Caps operator|(Allocator_Caps left, Allocator_Caps right) noexcept {
    left |= right;
    return left;
}

[[nodiscard]] constexpr Allocator_Caps operator&(Allocator_Caps left, Allocator_Caps right) noexcept {
    left &= right;
    return left;
}

[[nodiscard]] constexpr bool operator==(Allocator_Caps left, Allocator_Caps right) noexcept {
    return static_cast<u32>(left) == static_cast<u32>(right);
}

[[nodiscard]] constexpr bool operator!=(Allocator_Caps left, Allocator_Caps right) noexcept {
    return static_cast<u32>(left) != static_cast<u32>(right);
}

// One procedure plus an opaque data pointer. Pass it by value.
using Allocator_Proc = void *(*)(
        Allocator_Mode mode,
        usize size,
        usize old_size,
        usize alignment,
        void *old_memory,
        void *data) noexcept;

struct Allocator {
    Allocator_Proc proc = nullptr;
    void *data          = nullptr;
};

namespace detail {

[[nodiscard]] inline void *caps_pointer(Allocator_Caps caps) noexcept {
    return reinterpret_cast<void *>(static_cast<uptr>(static_cast<u32>(caps)));
}

[[nodiscard]] NOSTD_API Allocator get_thread_allocator() noexcept;

} // namespace detail

[[nodiscard]] constexpr bool is_valid(Allocator allocator) noexcept {
    return allocator.proc != nullptr;
}

// Uninitialized memory. Size 0 and out-of-memory both return null.
[[nodiscard]] inline void *allocate_uninitialized(
        Allocator allocator,
        usize size,
        usize alignment = DEFAULT_ALIGNMENT) noexcept {
    NOSTD_ASSERT(is_valid(allocator));
    NOSTD_ASSERT(is_power_of_two(alignment), "Alignment (%) must be a power of two!", alignment);
    if (size == 0) [[unlikely]] {
        return nullptr;
    }
    return allocator.proc(Allocator_Mode::ALLOCATE, size, 0, alignment, nullptr, allocator.data);
}

// Zeroed memory. Size 0 and out-of-memory both return null.
[[nodiscard]] inline void *allocate(Allocator allocator, usize size, usize alignment = DEFAULT_ALIGNMENT) noexcept {
    void *memory = allocate_uninitialized(allocator, size, alignment);
    fill_memory(memory, 0, size);
    return memory;
}

// Null is a no-op. Allocators without FREE keep the block until free_all or reset.
inline void free(Allocator allocator, void *memory) noexcept {
    if (memory == nullptr) [[unlikely]] {
        return;
    }
    NOSTD_ASSERT(is_valid(allocator));
    allocator.proc(Allocator_Mode::FREE, 0, 0, DEFAULT_ALIGNMENT, memory, allocator.data);
}

// Null `memory` allocates. `new_size` 0 frees and returns null.
[[nodiscard]] inline void *resize(
        Allocator allocator,
        void *memory,
        usize old_size,
        usize new_size,
        usize alignment = DEFAULT_ALIGNMENT) noexcept {
    NOSTD_ASSERT(is_valid(allocator));
    NOSTD_ASSERT(is_power_of_two(alignment), "Alignment (%) must be a power of two!", alignment);
    if (memory == nullptr) [[unlikely]] {
        return allocate(allocator, new_size, alignment);
    }
    if (new_size == 0) [[unlikely]] {
        free(allocator, memory);
        return nullptr;
    }
    return allocator.proc(Allocator_Mode::RESIZE, new_size, old_size, alignment, memory, allocator.data);
}

inline void free_all(Allocator allocator) noexcept {
    NOSTD_ASSERT(is_valid(allocator));
    allocator.proc(Allocator_Mode::FREE_ALL, 0, 0, DEFAULT_ALIGNMENT, nullptr, allocator.data);
}

// Uninitialized elements. Count 0 and out-of-memory both return null.
template <Is_Trivial_Value T>
[[nodiscard]] inline T *allocate_array_uninitialized(Allocator allocator, usize count) noexcept {
    usize bytes = 0;
    if (!try_multiply(&bytes, count, sizeof(T))) [[unlikely]] {
        return nullptr;
    }
    return static_cast<T *>(allocate_uninitialized(allocator, bytes, alignof(T)));
}

// Zeroed elements. Count 0 and out-of-memory both return null.
template <Is_Trivial_Value T>
[[nodiscard]] inline T *allocate_array(Allocator allocator, usize count) noexcept {
    usize bytes = 0;
    if (!try_multiply(&bytes, count, sizeof(T))) [[unlikely]] {
        return nullptr;
    }
    return static_cast<T *>(allocate(allocator, bytes, alignof(T)));
}

template <Is_Trivial_Value T>
[[nodiscard]] inline T *resize_array(
        Allocator allocator,
        T *memory,
        usize old_count,
        usize new_count) noexcept {
    usize old_bytes = 0;
    usize new_bytes = 0;
    if (!try_multiply(&old_bytes, old_count, sizeof(T))) [[unlikely]] {
        return nullptr;
    }
    if (!try_multiply(&new_bytes, new_count, sizeof(T))) [[unlikely]] {
        return nullptr;
    }
    return static_cast<T *>(resize(allocator, memory, old_bytes, new_bytes, alignof(T)));
}

// Count 0 returns null. Brace initialization value-initializes each element.
// MSVC does not accept `new T[count]()` as a constant expression.
template <Is_Trivial_Value T>
[[nodiscard]] NOSTD_CONSTEVAL T *comptime_allocate(usize count = 1) noexcept {
    if (count == 0) [[unlikely]] {
        return nullptr;
    }
    return new T[count]{};
}

// Count 0 frees `memory` and returns null. New elements are value-initialized.
template <Is_Trivial_Value T>
[[nodiscard]] NOSTD_CONSTEVAL T *comptime_resize(T *memory, usize old_count, usize new_count) noexcept {
    if (new_count == 0) [[unlikely]] {
        if (memory != nullptr) delete[] memory;
        return nullptr;
    }
    T *fresh = new T[new_count]{};
    if (memory != nullptr) {
        const usize kept = old_count < new_count ? old_count : new_count;
        copy(fresh, memory, kept);
        delete[] memory;
    }
    return fresh;
}

// Null is a no-op.
template <Is_Trivial_Value T>
NOSTD_CONSTEVAL void comptime_free(T *memory) noexcept {
    if (memory == nullptr) [[unlikely]] {
        return;
    }
    delete[] memory;
}

// At compile time `allocator` is ignored and storage comes from new/delete.
template <Is_Trivial_Value T>
[[nodiscard]] constexpr T *any_allocate_array(Allocator allocator, usize count) noexcept {
    if consteval {
        return comptime_allocate<T>(count);
    }
    return allocate_array<T>(allocator, count);
}

// At compile time `allocator` is ignored and storage comes from new/delete.
template <Is_Trivial_Value T>
[[nodiscard]] constexpr T *any_resize_array(
        Allocator allocator,
        T *memory,
        usize old_count,
        usize new_count) noexcept {
    if consteval {
        return comptime_resize<T>(memory, old_count, new_count);
    }
    return resize_array<T>(allocator, memory, old_count, new_count);
}

// At compile time `allocator` is ignored and storage comes from new/delete.
template <Is_Trivial_Value T>
constexpr void any_free_array(Allocator allocator, T *memory) noexcept {
    if consteval {
        comptime_free(memory);
        return;
    }
    free(allocator, memory);
}

// Returns the previous allocator. `allocator` must be valid.
NOSTD_API Allocator set_allocator(Allocator allocator) noexcept;
NOSTD_API void reset_allocator() noexcept;

[[nodiscard]] constexpr bool has_caps(Allocator_Caps caps, Allocator_Caps required) noexcept {
    return (static_cast<u32>(caps) & static_cast<u32>(required)) == static_cast<u32>(required);
}

[[nodiscard]] inline Allocator_Caps get_caps(Allocator allocator) noexcept {
    NOSTD_ASSERT(is_valid(allocator));
    void *result = allocator.proc(Allocator_Mode::GET_CAPS, 0, 0, DEFAULT_ALIGNMENT, nullptr, allocator.data);
    return static_cast<Allocator_Caps>(static_cast<u32>(reinterpret_cast<uptr>(result)));
}

[[nodiscard]] inline bool has_caps(Allocator allocator, Allocator_Caps required) noexcept {
    return has_caps(get_caps(allocator), required);
}

// At compile time this returns an empty allocator. Callers that allocate through
// any_* ignore it and use new/delete.
[[nodiscard]] constexpr Allocator get_allocator() noexcept {
    if consteval {
        return {};
    }
    return detail::get_thread_allocator();
}

[[nodiscard]] inline void *allocate_uninitialized(usize size, usize alignment = DEFAULT_ALIGNMENT) noexcept {
    return allocate_uninitialized(get_allocator(), size, alignment);
}

[[nodiscard]] inline void *allocate(usize size, usize alignment = DEFAULT_ALIGNMENT) noexcept {
    return allocate(get_allocator(), size, alignment);
}

// Same signature as ::free. Inside namespace nostd this is the one that is found.
// At global scope, with a using-directive, call nostd::free.
inline void free(void *memory) noexcept {
    free(get_allocator(), memory);
}

[[nodiscard]] inline void *resize(
        void *memory,
        usize old_size,
        usize new_size,
        usize alignment = DEFAULT_ALIGNMENT) noexcept {
    return resize(get_allocator(), memory, old_size, new_size, alignment);
}

inline void free_all() noexcept {
    free_all(get_allocator());
}

template <Is_Trivial_Value T>
[[nodiscard]] inline T *allocate_array_uninitialized(usize count) noexcept {
    return allocate_array_uninitialized<T>(get_allocator(), count);
}

template <Is_Trivial_Value T>
[[nodiscard]] inline T *allocate_array(usize count) noexcept {
    return allocate_array<T>(get_allocator(), count);
}

template <Is_Trivial_Value T>
[[nodiscard]] inline T *resize_array(T *memory, usize old_count, usize new_count) noexcept {
    return resize_array<T>(get_allocator(), memory, old_count, new_count);
}

} // namespace nostd

// Restores the previous thread allocator at the end of the enclosing scope.
#define NOSTD_PUSH_ALLOCATOR(allocator) NOSTD_PUSH_ALLOCATOR_IMPL(allocator, __LINE__)
#define NOSTD_PUSH_ALLOCATOR_IMPL(allocator, id)                                                 \
    const auto NOSTD_CONCAT(_nostd_previous_allocator_, id) = ::nostd::set_allocator(allocator); \
    defer { ::nostd::set_allocator(NOSTD_CONCAT(_nostd_previous_allocator_, id)); }
