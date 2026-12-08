#pragma once

#include <nostd/algorithm.hpp>
#include <nostd/array.hpp>
#include <nostd/assert.hpp>
#include <nostd/format.hpp>
#include <nostd/hash.hpp>
#include <nostd/mem/allocator.hpp>
#include <nostd/meta.hpp>
#include <nostd/panic.hpp>
#include <nostd/sort.hpp>
#include <nostd/types.hpp>

namespace nostd {

// Binary heap over `items`. Index 0 is the first element in `less` order.
// format_one, hash, operator==, to_slice, and the slice conversion follow that
// array, not sorted order, so two heaps with the same values in a different
// layout do not compare equal. min and max scan values with operator<, which
// can differ from the heap order.
template <Is_Trivial_Value T>
struct Heap {
    Array<T> items;

    [[nodiscard]] constexpr operator Slice<T>() noexcept;
    [[nodiscard]] constexpr operator Slice<const T>() const noexcept;
};

template <Is_Trivial_Value T>
struct Heap_Pop_Result {
    T value     = {};
    bool popped = false;
};

namespace detail {

struct Heap_Less_Than {
    template <typename T>
    [[nodiscard]] constexpr bool operator()(const T &left, const T &right) const noexcept {
        return left < right;
    }
};

template <typename T, typename Less>
constexpr void sift_up(T *data, usize index, const Less &less) noexcept {
    while (index > 0) {
        const usize parent = (index - 1) / 2;
        if (!less(data[index], data[parent])) break;
        swap(data + index, data + parent);
        index = parent;
    }
}

template <typename T, typename Less>
constexpr void sift_down(T *data, usize size, usize index, const Less &less) noexcept {
    while (true) {
        if (index > (USIZE_MAX - 1) / 2) break;
        const usize left = index * 2 + 1;
        if (left >= size) break;
        const usize right = left + 1;
        usize best        = left;
        if (right < size && less(data[right], data[left])) best = right;
        if (!less(data[best], data[index])) break;
        swap(data + index, data + best);
        index = best;
    }
}

} // namespace detail

template <Is_Trivial_Value T>
constexpr void init(Heap<T> *heap, usize capacity = 0, Allocator allocator = get_allocator()) noexcept {
    NOSTD_ASSERT(heap != nullptr);
    init(&heap->items, capacity, allocator);
}

template <Is_Trivial_Value T>
constexpr void init_with_allocator(Heap<T> *heap, Allocator allocator = get_allocator()) noexcept {
    NOSTD_ASSERT(heap != nullptr);
    init(heap, 0, allocator);
}

template <Is_Trivial_Value T>
constexpr void destroy(Heap<T> *heap) noexcept {
    NOSTD_ASSERT(heap != nullptr);
    destroy(&heap->items);
}

template <Is_Trivial_Value T>
constexpr void clear(Heap<T> *heap) noexcept {
    NOSTD_ASSERT(heap != nullptr);
    clear(&heap->items);
}

template <Is_Trivial_Value T>
constexpr void reserve(Heap<T> *heap, usize capacity) noexcept {
    NOSTD_ASSERT(heap != nullptr);
    reserve(&heap->items, capacity);
}

template <Is_Trivial_Value T>
constexpr void shrink_to_fit(Heap<T> *heap) noexcept {
    NOSTD_ASSERT(heap != nullptr);
    shrink_to_fit(&heap->items);
}

template <Is_Trivial_Value T, typename Less>
    requires Is_Less_Function<Less, T>
constexpr void push(Heap<T> *heap, const T &value, const Less &less) noexcept {
    NOSTD_ASSERT(heap != nullptr);
    append(&heap->items, value);
    detail::sift_up(heap->items.data, heap->items.size - 1, less);
}

template <Is_Trivial_Value T>
constexpr void push(Heap<T> *heap, const T &value) noexcept {
    push(heap, value, detail::Heap_Less_Than{});
}

template <Is_Trivial_Value T, typename Less>
    requires Is_Less_Function<Less, T>
[[nodiscard]] constexpr T pop(Heap<T> *heap, const Less &less) noexcept {
    NOSTD_ASSERT(heap != nullptr);
    if (heap->items.size == 0) [[unlikely]] {
        NOSTD_ASSERT(false, "Heap is empty!");
        NOSTD_PANIC("Heap is empty!");
    }

    const T result = heap->items.data[0];
    heap->items.size -= 1;
    if (heap->items.size > 0) {
        heap->items.data[0] = heap->items.data[heap->items.size];
        detail::sift_down(heap->items.data, heap->items.size, 0, less);
    }
    return result;
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr T pop(Heap<T> *heap) noexcept {
    return pop(heap, detail::Heap_Less_Than{});
}

template <Is_Trivial_Value T, typename Less>
    requires Is_Less_Function<Less, T>
[[nodiscard]] constexpr auto try_pop(Heap<T> *heap, const Less &less) noexcept -> Heap_Pop_Result<T> {
    NOSTD_ASSERT(heap != nullptr);
    if (heap->items.size == 0) return {};
    return {.value = pop(heap, less), .popped = true};
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr auto try_pop(Heap<T> *heap) noexcept -> Heap_Pop_Result<T> {
    return try_pop(heap, detail::Heap_Less_Than{});
}

template <Is_Trivial_Value T, typename Less>
    requires Is_Less_Function<Less, T>
constexpr void remove(Heap<T> *heap, usize index, const Less &less) noexcept {
    NOSTD_ASSERT(heap != nullptr);
    if (index >= heap->items.size) [[unlikely]] {
        NOSTD_ASSERT(false, "Heap index (%) is out of bounds (size: %)!", index, heap->items.size);
        NOSTD_PANIC("Heap index is out of bounds!");
    }

    heap->items.size -= 1;
    if (index == heap->items.size) return;

    heap->items.data[index] = heap->items.data[heap->items.size];
    if (index > 0) {
        const usize parent = (index - 1) / 2;
        if (less(heap->items.data[index], heap->items.data[parent])) {
            detail::sift_up(heap->items.data, index, less);
            return;
        }
    }
    detail::sift_down(heap->items.data, heap->items.size, index, less);
}

template <Is_Trivial_Value T>
constexpr void remove(Heap<T> *heap, usize index) noexcept {
    remove(heap, index, detail::Heap_Less_Than{});
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr const T &min(const Heap<T> &heap) noexcept {
    return min(heap.items);
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr const T &max(const Heap<T> &heap) noexcept {
    return max(heap.items);
}

template <Is_Trivial_Value T, typename U>
[[nodiscard]] constexpr usize count(const Heap<T> &heap, const U &value) noexcept {
    return count(heap.items, value);
}

template <Is_Trivial_Value T, typename U>
[[nodiscard]] constexpr bool operator==(const Heap<T> &left, const Heap<U> &right) noexcept {
    return ranges_equal(left.items.data, left.items.size, right.items.data, right.items.size);
}

template <Is_Trivial_Value T, typename U>
[[nodiscard]] constexpr bool operator!=(const Heap<T> &left, const Heap<U> &right) noexcept {
    return !(left == right);
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr bool is_empty(const Heap<T> &heap) noexcept {
    return heap.items.size == 0;
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr bool contains(const Heap<T> &heap, const T &value) noexcept {
    return contains(heap.items.data, heap.items.size, value);
}

template <Is_Trivial_Value T, typename Less>
    requires Is_Less_Function<Less, T>
[[nodiscard]] constexpr bool is_valid(const Heap<T> &heap, const Less &less) noexcept {
    for (usize index = 1; index < heap.items.size; index += 1) {
        const usize parent = (index - 1) / 2;
        if (less(heap.items.data[index], heap.items.data[parent])) return false;
    }
    return true;
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr bool is_valid(const Heap<T> &heap) noexcept {
    return is_valid(heap, detail::Heap_Less_Than{});
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr T *get_top(Heap<T> *heap) noexcept {
    NOSTD_ASSERT(heap != nullptr);
    if (heap->items.size == 0) return nullptr;
    return heap->items.data;
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr const T *get_top(const Heap<T> &heap) noexcept {
    if (heap.items.size == 0) return nullptr;
    return heap.items.data;
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr auto to_slice(Heap<T> *heap) noexcept -> Slice<T> {
    NOSTD_ASSERT(heap != nullptr);
    return to_slice(&heap->items);
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr auto to_slice(const Heap<T> &heap) noexcept -> Slice<const T> {
    return to_slice(heap.items);
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr Heap<T>::operator Slice<T>() noexcept {
    return to_slice(this);
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr Heap<T>::operator Slice<const T>() const noexcept {
    return to_slice(*this);
}

template <Is_Trivial_Value T, typename U>
[[nodiscard]] constexpr Find_Index find_index(const Heap<T> &heap, const U &needle) noexcept {
    return find_index(heap.items, needle);
}

template <Is_Character Char, Is_Trivial_Value T>
constexpr void format_one(Basic_Format_Buffer<Char> *buffer, const Heap<T> &value) noexcept {
    format_array(buffer, value.items.data, value.items.size);
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr u64 hash(const Heap<T> &heap) noexcept {
    return hash_range(heap.items.data, heap.items.size);
}

} // namespace nostd
