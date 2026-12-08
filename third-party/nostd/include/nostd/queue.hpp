#pragma once

#include <nostd/algorithm.hpp>
#include <nostd/assert.hpp>
#include <nostd/checked.hpp>
#include <nostd/format.hpp>
#include <nostd/hash.hpp>
#include <nostd/mem/allocator.hpp>
#include <nostd/mem/common.hpp>
#include <nostd/meta.hpp>
#include <nostd/panic.hpp>
#include <nostd/slice.hpp>
#include <nostd/sort.hpp>
#include <nostd/types.hpp>

namespace nostd {

// First automatic growth lands here, then capacity doubles.
inline constexpr usize QUEUE_MIN_CAPACITY = 8;

// Oldest element is at `head`. The sequence used by format_one, hash, operator==,
// and operator[] runs from `head` toward newer elements, wrapping at `capacity`.
// to_slice, the slice conversion, and sort rotate that sequence into [0, size).
// The conversion is mutable: a wrapped ring is not one const slice.
template <Is_Trivial_Value T>
struct Queue {
    T *data        = nullptr;
    usize size     = 0;
    usize capacity = 0;
    usize head     = 0;
    Allocator allocator;

    [[nodiscard]] constexpr T &operator[](usize index) noexcept;
    [[nodiscard]] constexpr const T &operator[](usize index) const noexcept;
    [[nodiscard]] constexpr operator Slice<T>() noexcept;
};

template <Is_Trivial_Value T>
struct Queue_Pop_Result {
    T value     = {};
    bool popped = false;
};

namespace detail {

template <typename T>
[[nodiscard]] constexpr usize get_queue_slot(const Queue<T> &queue, usize index) noexcept {
    const usize room = queue.capacity - queue.head;
    if (index < room) return queue.head + index;
    return index - room;
}

template <typename T>
[[nodiscard]] constexpr const T &queue_at(const Queue<T> &queue, usize index) noexcept {
    return queue.data[get_queue_slot(queue, index)];
}

template <Is_Trivial_Value T>
constexpr void remember_queue_allocator(Queue<T> *queue) noexcept {
    if (is_valid(queue->allocator)) [[likely]] {
        return;
    }
    if consteval {
        return;
    }
    queue->allocator = get_allocator();
    NOSTD_ASSERT(is_valid(queue->allocator));
}

// One sequence, including the wrap from the end of the buffer back to index 0.
// Matches hash_range of the same elements laid out contiguously.
template <Is_Trivial_Value T>
[[nodiscard]] constexpr u64 hash_queue(const Queue<T> &queue) noexcept {
    if (queue.size == 0 || queue.size <= queue.capacity - queue.head) {
        const T *data = queue.size == 0 ? nullptr : queue.data + queue.head;
        return hash_range(data, queue.size);
    }

    const usize tail   = queue.capacity - queue.head;
    const usize newest = queue.size - tail;
    if constexpr (Is_Character<T> || (sizeof(T) == 1 && (Is_Integer<T> || Is_Bool<T>))) {
        u64 result = FNV_64_OFFSET_BIAS;
        result     = hash_units<Byte_Hash_Kind::FNV1A_64>(queue.data + queue.head, tail, result);
        result     = hash_units<Byte_Hash_Kind::FNV1A_64>(queue.data, newest, result);
        return result;
    } else {
        u64 result = knuth_hash(static_cast<u64>(queue.size));
        for (usize index = 0; index < tail; index += 1) {
            result = combine_hashes(result, hash(queue.data[queue.head + index]));
        }
        for (usize index = 0; index < newest; index += 1) {
            result = combine_hashes(result, hash(queue.data[index]));
        }
        return result;
    }
}

// The sequence occupies [0, size) afterwards. Size 0 only clears `head`.
template <Is_Trivial_Value T>
constexpr void move_queue_to_front(Queue<T> *queue) noexcept {
    if (queue->head == 0 || queue->size == 0) {
        queue->head = 0;
        return;
    }

    NOSTD_ASSERT(queue->data != nullptr);
    NOSTD_ASSERT(queue->head < queue->capacity);
    if (queue->size <= queue->capacity - queue->head) {
        move(queue->data, queue->data + queue->head, queue->size);
    } else {
        reverse(queue->data, queue->head);
        reverse(queue->data + queue->head, queue->capacity - queue->head);
        reverse(queue->data, queue->capacity);
    }
    queue->head = 0;
}

} // namespace detail

template <Is_Trivial_Value T>
[[nodiscard]] constexpr T &Queue<T>::operator[](usize index) noexcept {
    NOSTD_ASSERT(data != nullptr);
    if (index >= size) [[unlikely]] {
        NOSTD_ASSERT(false, "Queue index (%) is out of bounds (size: %)!", index, size);
        NOSTD_PANIC("Queue index is out of bounds!");
    }
    return data[detail::get_queue_slot(*this, index)];
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr const T &Queue<T>::operator[](usize index) const noexcept {
    NOSTD_ASSERT(data != nullptr);
    if (index >= size) [[unlikely]] {
        NOSTD_ASSERT(false, "Queue index (%) is out of bounds (size: %)!", index, size);
        NOSTD_PANIC("Queue index is out of bounds!");
    }
    return data[detail::get_queue_slot(*this, index)];
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr T *try_get(Queue<T> *queue, usize index) noexcept {
    NOSTD_ASSERT(queue != nullptr);
    if (index >= queue->size) return nullptr;
    NOSTD_ASSERT(queue->data != nullptr);
    return queue->data + detail::get_queue_slot(*queue, index);
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr const T *try_get(const Queue<T> &queue, usize index) noexcept {
    if (index >= queue.size) return nullptr;
    NOSTD_ASSERT(queue.data != nullptr);
    return queue.data + detail::get_queue_slot(queue, index);
}

template <Is_Trivial_Value T>
constexpr void reserve(Queue<T> *queue, usize capacity) noexcept;

// At compile time `allocator` is ignored and storage comes from new/delete.
template <Is_Trivial_Value T>
constexpr void init(Queue<T> *queue, usize capacity = 0, Allocator allocator = get_allocator()) noexcept {
    NOSTD_ASSERT(queue != nullptr);
    NOSTD_ASSERT(queue->data == nullptr, "Queue is already initialized!");
    if !consteval {
        NOSTD_ASSERT(is_valid(allocator));
    }

    queue->size      = 0;
    queue->capacity  = 0;
    queue->head      = 0;
    queue->allocator = allocator;
    if (capacity > 0) reserve(queue, capacity);
}

// At compile time `allocator` is ignored and storage comes from new/delete.
template <Is_Trivial_Value T>
constexpr void init_with_allocator(Queue<T> *queue, Allocator allocator = get_allocator()) noexcept {
    NOSTD_ASSERT(queue != nullptr);
    NOSTD_ASSERT(queue->data == nullptr, "Queue is already initialized!");
    if !consteval {
        NOSTD_ASSERT(is_valid(allocator));
    }

    init(queue, 0, allocator);
}

// At compile time the stored allocator is ignored and storage comes from new/delete.
template <Is_Trivial_Value T>
constexpr void destroy(Queue<T> *queue) noexcept {
    NOSTD_ASSERT(queue != nullptr);

    if (queue->data != nullptr) {
        if !consteval {
            NOSTD_ASSERT(is_valid(queue->allocator));
        }
        any_free_array(queue->allocator, queue->data);
    }
    queue->data      = nullptr;
    queue->size      = 0;
    queue->capacity  = 0;
    queue->head      = 0;
    queue->allocator = {};
}

template <Is_Trivial_Value T>
constexpr void clear(Queue<T> *queue) noexcept {
    NOSTD_ASSERT(queue != nullptr);
    queue->size = 0;
    queue->head = 0;
}

// At compile time the stored allocator is ignored and storage comes from new/delete.
template <Is_Trivial_Value T>
[[nodiscard]] constexpr bool try_reserve(Queue<T> *queue, usize capacity) noexcept {
    NOSTD_ASSERT(queue != nullptr);
    NOSTD_ASSERT(queue->size <= queue->capacity);

    if (queue->size == 0) queue->head = 0;
    if (capacity <= queue->capacity) return true;

    detail::remember_queue_allocator(queue);
    const usize old_capacity = queue->capacity;
    T *memory = any_resize_array(queue->allocator, queue->data, old_capacity, capacity);
    if (memory == nullptr) [[unlikely]] {
        return false;
    }

    queue->data     = memory;
    queue->capacity = capacity;
    // The occupied range may wrap. Move the older tail to the end of the new
    // buffer so the free span stays contiguous in front of `head`.
    if (queue->head != 0 && queue->size > old_capacity - queue->head) {
        const usize tail     = old_capacity - queue->head;
        const usize new_head = capacity - tail;
        move(memory + new_head, memory + queue->head, tail);
        queue->head = new_head;
    }
    return true;
}

template <Is_Trivial_Value T>
constexpr void reserve(Queue<T> *queue, usize capacity) noexcept {
    if (try_reserve(queue, capacity)) [[likely]] {
        return;
    }
    NOSTD_PANIC("Queue allocation failed!");
}

// Drops spare capacity and lays the elements out from index 0.
// Size 0 frees the buffer and keeps the allocator. A failed shrink keeps the
// elements and the capacity. It may still move the sequence to index 0.
template <Is_Trivial_Value T>
[[nodiscard]] constexpr bool try_shrink_to_fit(Queue<T> *queue) noexcept {
    NOSTD_ASSERT(queue != nullptr);
    NOSTD_ASSERT(queue->size <= queue->capacity);

    if (queue->size == 0) queue->head = 0;
    if (queue->capacity == queue->size) return true;

    detail::remember_queue_allocator(queue);
    if (queue->size == 0) {
        any_free_array(queue->allocator, queue->data);
        queue->data     = nullptr;
        queue->capacity = 0;
        return true;
    }

    detail::move_queue_to_front(queue);
    T *memory = any_resize_array(queue->allocator, queue->data, queue->capacity, queue->size);
    if (memory == nullptr) [[unlikely]] {
        return false;
    }

    queue->data     = memory;
    queue->capacity = queue->size;
    return true;
}

template <Is_Trivial_Value T>
constexpr void shrink_to_fit(Queue<T> *queue) noexcept {
    if (try_shrink_to_fit(queue)) [[likely]] {
        return;
    }
    NOSTD_PANIC("Queue allocation failed!");
}

template <Is_Trivial_Value T>
constexpr void push(Queue<T> *queue, const T &value) noexcept {
    NOSTD_ASSERT(queue != nullptr);

    const T saved = value;
    if (queue->size == queue->capacity) {
        usize required = 0;
        if (!try_add(&required, queue->size, usize{1})) [[unlikely]] {
            NOSTD_ASSERT(false, "Queue size overflow: size (%) + 1!", queue->size);
            NOSTD_PANIC("Queue size overflow!");
        }
        reserve(queue, grow_capacity(queue->capacity, required, QUEUE_MIN_CAPACITY));
    }

    const usize slot = detail::get_queue_slot(*queue, queue->size);
    queue->data[slot] = saved;
    queue->size += 1;
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr T pop(Queue<T> *queue) noexcept {
    NOSTD_ASSERT(queue != nullptr);
    if (queue->size == 0) [[unlikely]] {
        NOSTD_ASSERT(false, "Queue is empty!");
        NOSTD_PANIC("Queue is empty!");
    }

    const T value = queue->data[queue->head];
    queue->size -= 1;
    if (queue->size == 0) {
        queue->head = 0;
    } else {
        queue->head += 1;
        if (queue->head == queue->capacity) queue->head = 0;
    }
    return value;
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr auto try_pop(Queue<T> *queue) noexcept -> Queue_Pop_Result<T> {
    NOSTD_ASSERT(queue != nullptr);
    if (queue->size == 0) return {};
    return {.value = pop(queue), .popped = true};
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr const T &min(const Queue<T> &queue) noexcept {
    static_assert(Is_Less_Comparable<T>, "min() expects the element type to support <!");
    if (queue.data == nullptr || queue.size == 0) [[unlikely]] {
        NOSTD_ASSERT(queue.data != nullptr && queue.size > 0, "min() expects a non-empty range (size: %)!", queue.size);
        NOSTD_PANIC("min() expects a non-empty range!");
    }

    usize best = 0;
    for (usize index = 1; index < queue.size; index += 1) {
        if (detail::queue_at(queue, index) < detail::queue_at(queue, best)) best = index;
    }
    return detail::queue_at(queue, best);
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr const T &max(const Queue<T> &queue) noexcept {
    static_assert(Is_Less_Comparable<T>, "max() expects the element type to support <!");
    if (queue.data == nullptr || queue.size == 0) [[unlikely]] {
        NOSTD_ASSERT(queue.data != nullptr && queue.size > 0, "max() expects a non-empty range (size: %)!", queue.size);
        NOSTD_PANIC("max() expects a non-empty range!");
    }

    usize best = 0;
    for (usize index = 1; index < queue.size; index += 1) {
        if (detail::queue_at(queue, best) < detail::queue_at(queue, index)) best = index;
    }
    return detail::queue_at(queue, best);
}

template <Is_Trivial_Value T, typename U>
[[nodiscard]] constexpr usize count(const Queue<T> &queue, const U &value) noexcept {
    static_assert(Is_Equal_Comparable<T, U>, "count() expects the element type to support ==!");
    NOSTD_ASSERT(queue.data != nullptr || queue.size == 0);

    usize found = 0;
    for (usize index = 0; index < queue.size; index += 1) {
        if (Default_Equal{}(detail::queue_at(queue, index), value)) found += 1;
    }
    return found;
}

template <Is_Trivial_Value T, typename U>
[[nodiscard]] constexpr bool operator==(const Queue<T> &left, const Queue<U> &right) noexcept {
    static_assert(Is_Equal_Comparable<T, U>, "operator==() expects the element types to support ==!");

    if (left.size != right.size) return false;
    for (usize index = 0; index < left.size; index += 1) {
        if (!Default_Equal{}(detail::queue_at(left, index), detail::queue_at(right, index))) return false;
    }
    return true;
}

template <Is_Trivial_Value T, typename U>
[[nodiscard]] constexpr bool operator!=(const Queue<T> &left, const Queue<U> &right) noexcept {
    return !(left == right);
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr bool is_empty(const Queue<T> &queue) noexcept {
    return queue.size == 0;
}

template <Is_Trivial_Value T, typename U>
[[nodiscard]] constexpr Find_Index find_index(const Queue<T> &queue, const U &needle) noexcept;

template <Is_Trivial_Value T, typename U>
[[nodiscard]] constexpr bool contains(const Queue<T> &queue, const U &needle) noexcept {
    return find_index(queue, needle).found;
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr T *get_first(Queue<T> *queue) noexcept {
    NOSTD_ASSERT(queue != nullptr);
    if (queue->size == 0) return nullptr;
    return queue->data + queue->head;
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr const T *get_first(const Queue<T> &queue) noexcept {
    if (queue.size == 0) return nullptr;
    return queue.data + queue.head;
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr T *get_last(Queue<T> *queue) noexcept {
    NOSTD_ASSERT(queue != nullptr);
    if (queue->size == 0) return nullptr;
    return queue->data + detail::get_queue_slot(*queue, queue->size - 1);
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr const T *get_last(const Queue<T> &queue) noexcept {
    if (queue.size == 0) return nullptr;
    return &detail::queue_at(queue, queue.size - 1);
}

// Rotates storage so the live range occupies [0, size). Logical order stays the same.
template <Is_Trivial_Value T>
[[nodiscard]] constexpr auto to_slice(Queue<T> *queue) noexcept -> Slice<T> {
    NOSTD_ASSERT(queue != nullptr);
    detail::move_queue_to_front(queue);
    return create_slice(queue->data, queue->size);
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr Queue<T>::operator Slice<T>() noexcept {
    return to_slice(this);
}

template <Is_Trivial_Value T, typename U>
[[nodiscard]] constexpr Find_Index find_index(const Queue<T> &queue, const U &needle) noexcept {
    static_assert(Is_Equal_Comparable<T, U>, "find_index() expects the element type to support ==!");
    NOSTD_ASSERT(queue.data != nullptr || queue.size == 0);

    for (usize index = 0; index < queue.size; index += 1) {
        if (Default_Equal{}(detail::queue_at(queue, index), needle)) return {.index = index, .found = true};
    }
    return {};
}

template <Is_Trivial_Value T>
constexpr void sort(Queue<T> *queue, Allocator allocator = get_allocator()) noexcept {
    NOSTD_ASSERT(queue != nullptr);
    detail::move_queue_to_front(queue);
    sort(queue->data, queue->size, allocator);
}

template <Is_Trivial_Value T, typename Less>
    requires Is_Less_Function<Less, T>
constexpr void sort(Queue<T> *queue, const Less &less, Allocator allocator = get_allocator()) noexcept {
    NOSTD_ASSERT(queue != nullptr);
    detail::move_queue_to_front(queue);
    sort(queue->data, queue->size, less, allocator);
}

template <Is_Trivial_Value T>
constexpr void stable_sort(Queue<T> *queue, Allocator allocator = get_allocator()) noexcept {
    NOSTD_ASSERT(queue != nullptr);
    detail::move_queue_to_front(queue);
    stable_sort(queue->data, queue->size, allocator);
}

template <Is_Trivial_Value T, typename Less>
    requires Is_Less_Function<Less, T>
constexpr void stable_sort(Queue<T> *queue, const Less &less, Allocator allocator = get_allocator()) noexcept {
    NOSTD_ASSERT(queue != nullptr);
    detail::move_queue_to_front(queue);
    stable_sort(queue->data, queue->size, less, allocator);
}

template <Is_Trivial_Value T, typename Less>
    requires Is_Less_Function<Less, T>
[[nodiscard]] constexpr bool is_sorted(const Queue<T> &queue, const Less &less) noexcept {
    NOSTD_ASSERT(queue.data != nullptr || queue.size == 0);

    for (usize index = 1; index < queue.size; index += 1) {
        if (less(detail::queue_at(queue, index), detail::queue_at(queue, index - 1))) return false;
    }
    return true;
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr bool is_sorted(const Queue<T> &queue) noexcept {
    static_assert(Is_Less_Comparable<T>, "is_sorted() expects the element type to support <!");
    return is_sorted(queue, detail::Sort_Less_Than{});
}

template <Is_Character Char, Is_Trivial_Value T>
constexpr void format_one(Basic_Format_Buffer<Char> *buffer, const Queue<T> &value) noexcept {
    NOSTD_ASSERT(buffer != nullptr);

    append(buffer, static_cast<Char>('['));
    for (usize index = 0; index < value.size; index += 1) {
        if (index > 0) append_ascii(buffer, ", ");
        format_argument(buffer, detail::queue_at(value, index));
    }
    append(buffer, static_cast<Char>(']'));
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr u64 hash(const Queue<T> &queue) noexcept {
    return detail::hash_queue(queue);
}

} // namespace nostd
