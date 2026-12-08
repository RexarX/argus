#pragma once

#include <nostd/array.hpp>
#include <nostd/assert.hpp>
#include <nostd/format.hpp>
#include <nostd/hash.hpp>
#include <nostd/mem/allocator.hpp>
#include <nostd/meta.hpp>
#include <nostd/types.hpp>

namespace nostd {

// Bottom is index 0. get_top is the last element. format_one, hash, operator==,
// to_slice, and the slice conversion use that bottom-to-top sequence. sort
// reorders it, so the new last element becomes the top.
template <Is_Trivial_Value T>
struct Stack {
    Array<T> items;

    [[nodiscard]] constexpr operator Slice<T>() noexcept;
    [[nodiscard]] constexpr operator Slice<const T>() const noexcept;
};

template <Is_Trivial_Value T>
struct Stack_Pop_Result {
    T value     = {};
    bool popped = false;
};

template <Is_Trivial_Value T>
constexpr void init(Stack<T> *stack, usize capacity = 0, Allocator allocator = get_allocator()) noexcept {
    NOSTD_ASSERT(stack != nullptr);
    init(&stack->items, capacity, allocator);
}

template <Is_Trivial_Value T>
constexpr void init_with_allocator(Stack<T> *stack, Allocator allocator = get_allocator()) noexcept {
    NOSTD_ASSERT(stack != nullptr);
    init(stack, 0, allocator);
}

template <Is_Trivial_Value T>
constexpr void destroy(Stack<T> *stack) noexcept {
    NOSTD_ASSERT(stack != nullptr);
    destroy(&stack->items);
}

template <Is_Trivial_Value T>
constexpr void clear(Stack<T> *stack) noexcept {
    NOSTD_ASSERT(stack != nullptr);
    clear(&stack->items);
}

template <Is_Trivial_Value T>
constexpr void reserve(Stack<T> *stack, usize capacity) noexcept {
    NOSTD_ASSERT(stack != nullptr);
    reserve(&stack->items, capacity);
}

template <Is_Trivial_Value T>
constexpr void shrink_to_fit(Stack<T> *stack) noexcept {
    NOSTD_ASSERT(stack != nullptr);
    shrink_to_fit(&stack->items);
}

template <Is_Trivial_Value T>
constexpr void push(Stack<T> *stack, const T &value) noexcept {
    NOSTD_ASSERT(stack != nullptr);
    append(&stack->items, value);
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr T pop(Stack<T> *stack) noexcept {
    NOSTD_ASSERT(stack != nullptr);
    return pop(&stack->items);
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr auto try_pop(Stack<T> *stack) noexcept -> Stack_Pop_Result<T> {
    NOSTD_ASSERT(stack != nullptr);
    if (stack->items.size == 0) return {};
    return {.value = pop(stack), .popped = true};
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr const T &min(const Stack<T> &stack) noexcept {
    return min(stack.items);
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr const T &max(const Stack<T> &stack) noexcept {
    return max(stack.items);
}

template <Is_Trivial_Value T, typename U>
[[nodiscard]] constexpr usize count(const Stack<T> &stack, const U &value) noexcept {
    return count(stack.items, value);
}

template <Is_Trivial_Value T, typename U>
[[nodiscard]] constexpr bool operator==(const Stack<T> &left, const Stack<U> &right) noexcept {
    return left.items == right.items;
}

template <Is_Trivial_Value T, typename U>
[[nodiscard]] constexpr bool operator!=(const Stack<T> &left, const Stack<U> &right) noexcept {
    return !(left == right);
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr bool is_empty(const Stack<T> &stack) noexcept {
    return stack.items.size == 0;
}

template <Is_Trivial_Value T, typename U>
[[nodiscard]] constexpr bool contains(const Stack<T> &stack, const U &needle) noexcept {
    return contains(stack.items, needle);
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr T *get_top(Stack<T> *stack) noexcept {
    NOSTD_ASSERT(stack != nullptr);
    return get_last(&stack->items);
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr const T *get_top(const Stack<T> &stack) noexcept {
    return get_last(stack.items);
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr auto to_slice(Stack<T> *stack) noexcept -> Slice<T> {
    NOSTD_ASSERT(stack != nullptr);
    return to_slice(&stack->items);
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr auto to_slice(const Stack<T> &stack) noexcept -> Slice<const T> {
    return to_slice(stack.items);
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr Stack<T>::operator Slice<T>() noexcept {
    return to_slice(this);
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr Stack<T>::operator Slice<const T>() const noexcept {
    return to_slice(*this);
}

template <Is_Trivial_Value T, typename U>
[[nodiscard]] constexpr Find_Index find_index(const Stack<T> &stack, const U &needle) noexcept {
    return find_index(stack.items, needle);
}

template <Is_Trivial_Value T>
constexpr void sort(Stack<T> *stack, Allocator allocator = get_allocator()) noexcept {
    NOSTD_ASSERT(stack != nullptr);
    sort(&stack->items, allocator);
}

template <Is_Trivial_Value T, typename Less>
    requires Is_Less_Function<Less, T>
constexpr void sort(Stack<T> *stack, const Less &less, Allocator allocator = get_allocator()) noexcept {
    NOSTD_ASSERT(stack != nullptr);
    sort(&stack->items, less, allocator);
}

template <Is_Trivial_Value T>
constexpr void stable_sort(Stack<T> *stack, Allocator allocator = get_allocator()) noexcept {
    NOSTD_ASSERT(stack != nullptr);
    stable_sort(&stack->items, allocator);
}

template <Is_Trivial_Value T, typename Less>
    requires Is_Less_Function<Less, T>
constexpr void stable_sort(Stack<T> *stack, const Less &less, Allocator allocator = get_allocator()) noexcept {
    NOSTD_ASSERT(stack != nullptr);
    stable_sort(&stack->items, less, allocator);
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr bool is_sorted(const Stack<T> &stack) noexcept {
    return is_sorted(stack.items);
}

template <Is_Trivial_Value T, typename Less>
    requires Is_Less_Function<Less, T>
[[nodiscard]] constexpr bool is_sorted(const Stack<T> &stack, const Less &less) noexcept {
    return is_sorted(stack.items, less);
}

template <Is_Character Char, Is_Trivial_Value T>
constexpr void format_one(Basic_Format_Buffer<Char> *buffer, const Stack<T> &value) noexcept {
    format_array(buffer, value.items.data, value.items.size);
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr u64 hash(const Stack<T> &stack) noexcept {
    return hash_range(stack.items.data, stack.items.size);
}

} // namespace nostd
