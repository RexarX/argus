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
inline constexpr usize DEQUEUE_MIN_CAPACITY = 8;

// `head` is the front. The sequence used by format_one, hash, operator==, and
// operator[] runs from `head` toward the back, wrapping at `capacity`.
// to_slice, the slice conversion, and sort rotate that sequence into [0, size).
// The conversion is mutable: a wrapped ring is not one const slice.
template <Is_Trivial_Value T>
struct Dequeue {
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
struct Dequeue_Pop_Result {
    T value     = {};
    bool popped = false;
};

namespace detail {

template <typename T>
[[nodiscard]] constexpr usize dequeue_slot(const Dequeue<T> &dequeue, usize index) noexcept {
    const usize room = dequeue.capacity - dequeue.head;
    if (index < room) return dequeue.head + index;
    return index - room;
}

template <typename T>
[[nodiscard]] constexpr const T &dequeue_at(const Dequeue<T> &dequeue, usize index) noexcept {
    return dequeue.data[dequeue_slot(dequeue, index)];
}

template <Is_Trivial_Value T>
constexpr void remember_dequeue_allocator(Dequeue<T> *dequeue) noexcept {
    if (is_valid(dequeue->allocator)) [[likely]] {
        return;
    }
    if consteval {
        return;
    }
    dequeue->allocator = get_allocator();
    NOSTD_ASSERT(is_valid(dequeue->allocator));
}

// `head` is 0 and the elements occupy [0, size) afterwards. A wrapped buffer
// whose pieces both outgrow the new slack is copied in order by the caller.
template <Is_Trivial_Value T>
constexpr void normalize_dequeue(Dequeue<T> *dequeue, T *memory, usize old_capacity) noexcept {
    if (dequeue->size == 0 || dequeue->head == 0) {
        dequeue->head = 0;
        return;
    }

    const usize old_head     = dequeue->head;
    const usize size         = dequeue->size;
    const usize new_capacity = dequeue->capacity;
    if (size <= old_capacity - old_head) {
        move(memory, memory + old_head, size);
        dequeue->head = 0;
        return;
    }

    const usize tail   = old_capacity - old_head;
    const usize newest = size - tail;
    const usize slack  = new_capacity - old_capacity;
    NOSTD_ASSERT(tail <= slack || newest <= slack, "Wrapped dequeue growth needs a free copy!");

    // Older elements move to the end of the new buffer. Newer ones stay at index 0.
    const usize new_head = new_capacity - tail;
    move(memory + new_head, memory + old_head, tail);

    if (tail <= slack) {
        // The older run now fits in the gap after the newer run. Rotate that
        // contiguous newer+older sequence into older+newer.
        move(memory + newest, memory + new_head, tail);
        reverse(memory, newest);
        reverse(memory + newest, tail);
        reverse(memory, size);
    } else {
        const usize block = new_head - newest;
        move(memory + block, memory, newest);
        move(memory, memory + block, size);
        reverse(memory, newest);
        reverse(memory + newest, tail);
        reverse(memory, size);
    }
    dequeue->head = 0;
}

// The sequence occupies [0, size) afterwards. Size 0 only clears `head`.
template <Is_Trivial_Value T>
constexpr void move_dequeue_to_front(Dequeue<T> *dequeue) noexcept {
    if (dequeue->head == 0 || dequeue->size == 0) {
        dequeue->head = 0;
        return;
    }

    NOSTD_ASSERT(dequeue->data != nullptr);
    NOSTD_ASSERT(dequeue->head < dequeue->capacity);
    if (dequeue->size <= dequeue->capacity - dequeue->head) {
        move(dequeue->data, dequeue->data + dequeue->head, dequeue->size);
    } else {
        reverse(dequeue->data, dequeue->head);
        reverse(dequeue->data + dequeue->head, dequeue->capacity - dequeue->head);
        reverse(dequeue->data, dequeue->capacity);
    }
    dequeue->head = 0;
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr u64 hash_dequeue(const Dequeue<T> &dequeue) noexcept {
    if (dequeue.size == 0 || dequeue.size <= dequeue.capacity - dequeue.head) {
        const T *data = dequeue.size == 0 ? nullptr : dequeue.data + dequeue.head;
        return hash_range(data, dequeue.size);
    }

    const usize tail   = dequeue.capacity - dequeue.head;
    const usize newest = dequeue.size - tail;
    if constexpr (Is_Character<T> || (sizeof(T) == 1 && (Is_Integer<T> || Is_Bool<T>))) {
        u64 result = FNV_64_OFFSET_BIAS;
        result     = hash_units<Byte_Hash_Kind::FNV1A_64>(dequeue.data + dequeue.head, tail, result);
        result     = hash_units<Byte_Hash_Kind::FNV1A_64>(dequeue.data, newest, result);
        return result;
    } else {
        u64 result = knuth_hash(static_cast<u64>(dequeue.size));
        for (usize index = 0; index < tail; index += 1) {
            result = combine_hashes(result, hash(dequeue.data[dequeue.head + index]));
        }
        for (usize index = 0; index < newest; index += 1) {
            result = combine_hashes(result, hash(dequeue.data[index]));
        }
        return result;
    }
}

} // namespace detail

template <Is_Trivial_Value T>
[[nodiscard]] constexpr T &Dequeue<T>::operator[](usize index) noexcept {
    NOSTD_ASSERT(data != nullptr);
    if (index >= size) [[unlikely]] {
        NOSTD_ASSERT(false, "Dequeue index (%) is out of bounds (size: %)!", index, size);
        NOSTD_PANIC("Dequeue index is out of bounds!");
    }
    return data[detail::dequeue_slot(*this, index)];
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr const T &Dequeue<T>::operator[](usize index) const noexcept {
    NOSTD_ASSERT(data != nullptr);
    if (index >= size) [[unlikely]] {
        NOSTD_ASSERT(false, "Dequeue index (%) is out of bounds (size: %)!", index, size);
        NOSTD_PANIC("Dequeue index is out of bounds!");
    }
    return data[detail::dequeue_slot(*this, index)];
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr T *try_get(Dequeue<T> *dequeue, usize index) noexcept {
    NOSTD_ASSERT(dequeue != nullptr);
    if (index >= dequeue->size) return nullptr;
    NOSTD_ASSERT(dequeue->data != nullptr);
    return dequeue->data + detail::dequeue_slot(*dequeue, index);
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr const T *try_get(const Dequeue<T> &dequeue, usize index) noexcept {
    if (index >= dequeue.size) return nullptr;
    NOSTD_ASSERT(dequeue.data != nullptr);
    return dequeue.data + detail::dequeue_slot(dequeue, index);
}

template <Is_Trivial_Value T>
constexpr void reserve(Dequeue<T> *dequeue, usize capacity) noexcept;

// At compile time `allocator` is ignored and storage comes from new/delete.
template <Is_Trivial_Value T>
constexpr void init(Dequeue<T> *dequeue, usize capacity = 0, Allocator allocator = get_allocator()) noexcept {
    NOSTD_ASSERT(dequeue != nullptr);
    NOSTD_ASSERT(dequeue->data == nullptr, "Dequeue is already initialized!");
    if !consteval {
        NOSTD_ASSERT(is_valid(allocator));
    }

    dequeue->size      = 0;
    dequeue->capacity  = 0;
    dequeue->head      = 0;
    dequeue->allocator = allocator;
    if (capacity > 0) reserve(dequeue, capacity);
}

// At compile time `allocator` is ignored and storage comes from new/delete.
template <Is_Trivial_Value T>
constexpr void init_with_allocator(Dequeue<T> *dequeue, Allocator allocator = get_allocator()) noexcept {
    NOSTD_ASSERT(dequeue != nullptr);
    NOSTD_ASSERT(dequeue->data == nullptr, "Dequeue is already initialized!");
    if !consteval {
        NOSTD_ASSERT(is_valid(allocator));
    }

    init(dequeue, 0, allocator);
}

// At compile time the stored allocator is ignored and storage comes from new/delete.
template <Is_Trivial_Value T>
constexpr void destroy(Dequeue<T> *dequeue) noexcept {
    NOSTD_ASSERT(dequeue != nullptr);

    if (dequeue->data != nullptr) {
        if !consteval {
            NOSTD_ASSERT(is_valid(dequeue->allocator));
        }
        any_free_array(dequeue->allocator, dequeue->data);
    }
    dequeue->data      = nullptr;
    dequeue->size      = 0;
    dequeue->capacity  = 0;
    dequeue->head      = 0;
    dequeue->allocator = {};
}

template <Is_Trivial_Value T>
constexpr void clear(Dequeue<T> *dequeue) noexcept {
    NOSTD_ASSERT(dequeue != nullptr);
    dequeue->size = 0;
    dequeue->head = 0;
}

// At compile time the stored allocator is ignored and storage comes from new/delete.
template <Is_Trivial_Value T>
[[nodiscard]] constexpr bool try_reserve(Dequeue<T> *dequeue, usize capacity) noexcept {
    NOSTD_ASSERT(dequeue != nullptr);
    NOSTD_ASSERT(dequeue->size <= dequeue->capacity);
    if (dequeue->size == 0) dequeue->head = 0;
    if (capacity <= dequeue->capacity) return true;

    detail::remember_dequeue_allocator(dequeue);
    const usize old_capacity = dequeue->capacity;
    const usize old_head     = dequeue->head;
    const bool wrapped       = old_head != 0 && dequeue->size > old_capacity - old_head;
    if (wrapped) {
        const usize tail   = old_capacity - old_head;
        const usize newest = dequeue->size - tail;
        const usize slack  = capacity - old_capacity;
        // Neither piece fits beside the other in the new slack. Copy the
        // logical order into a fresh buffer instead of rotating in place.
        if (tail > slack && newest > slack) {
            T *fresh = any_allocate_array<T>(dequeue->allocator, capacity);
            if (fresh == nullptr) [[unlikely]] {
                return false;
            }
            for (usize index = 0; index < dequeue->size; index += 1) {
                fresh[index] = detail::dequeue_at(*dequeue, index);
            }
            any_free_array(dequeue->allocator, dequeue->data);
            dequeue->data     = fresh;
            dequeue->capacity = capacity;
            dequeue->head     = 0;
            return true;
        }
    }

    T *memory = any_resize_array(dequeue->allocator, dequeue->data, old_capacity, capacity);
    if (memory == nullptr) [[unlikely]] {
        return false;
    }

    dequeue->data     = memory;
    dequeue->capacity = capacity;
    detail::normalize_dequeue(dequeue, memory, old_capacity);
    return true;
}

template <Is_Trivial_Value T>
constexpr void reserve(Dequeue<T> *dequeue, usize capacity) noexcept {
    if (try_reserve(dequeue, capacity)) [[likely]] {
        return;
    }
    NOSTD_PANIC("Dequeue allocation failed!");
}

// Drops spare capacity and lays the elements out from index 0.
// Size 0 frees the buffer and keeps the allocator. A failed shrink keeps the
// elements and the capacity. It may still move the sequence to index 0.
template <Is_Trivial_Value T>
[[nodiscard]] constexpr bool try_shrink_to_fit(Dequeue<T> *dequeue) noexcept {
    NOSTD_ASSERT(dequeue != nullptr);
    NOSTD_ASSERT(dequeue->size <= dequeue->capacity);
    if (dequeue->size == 0) dequeue->head = 0;
    if (dequeue->capacity == dequeue->size) return true;

    detail::remember_dequeue_allocator(dequeue);
    if (dequeue->size == 0) {
        any_free_array(dequeue->allocator, dequeue->data);
        dequeue->data     = nullptr;
        dequeue->capacity = 0;
        return true;
    }

    detail::move_dequeue_to_front(dequeue);
    T *memory = any_resize_array(dequeue->allocator, dequeue->data, dequeue->capacity, dequeue->size);
    if (memory == nullptr) [[unlikely]] {
        return false;
    }

    dequeue->data     = memory;
    dequeue->capacity = dequeue->size;
    return true;
}

template <Is_Trivial_Value T>
constexpr void shrink_to_fit(Dequeue<T> *dequeue) noexcept {
    if (try_shrink_to_fit(dequeue)) [[likely]] {
        return;
    }
    NOSTD_PANIC("Dequeue allocation failed!");
}

template <Is_Trivial_Value T>
constexpr void push_last(Dequeue<T> *dequeue, const T &value) noexcept {
    NOSTD_ASSERT(dequeue != nullptr);

    const T saved = value;
    if (dequeue->size == dequeue->capacity) {
        usize required = 0;
        if (!try_add(&required, dequeue->size, usize{1})) [[unlikely]] {
            NOSTD_ASSERT(false, "Dequeue size overflow: size (%) + 1!", dequeue->size);
            NOSTD_PANIC("Dequeue size overflow!");
        }
        reserve(dequeue, grow_capacity(dequeue->capacity, required, DEQUEUE_MIN_CAPACITY));
    }

    const usize slot = detail::dequeue_slot(*dequeue, dequeue->size);
    dequeue->data[slot] = saved;
    dequeue->size += 1;
}

template <Is_Trivial_Value T>
constexpr void push_first(Dequeue<T> *dequeue, const T &value) noexcept {
    NOSTD_ASSERT(dequeue != nullptr);

    const T saved = value;
    if (dequeue->size == dequeue->capacity) {
        usize required = 0;
        if (!try_add(&required, dequeue->size, usize{1})) [[unlikely]] {
            NOSTD_ASSERT(false, "Dequeue size overflow: size (%) + 1!", dequeue->size);
            NOSTD_PANIC("Dequeue size overflow!");
        }
        reserve(dequeue, grow_capacity(dequeue->capacity, required, DEQUEUE_MIN_CAPACITY));
    }

    if (dequeue->head == 0) dequeue->head = dequeue->capacity - 1;
    else dequeue->head -= 1;
    dequeue->data[dequeue->head] = saved;
    dequeue->size += 1;
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr T pop_first(Dequeue<T> *dequeue) noexcept {
    NOSTD_ASSERT(dequeue != nullptr);
    if (dequeue->size == 0) [[unlikely]] {
        NOSTD_ASSERT(false, "Dequeue is empty!");
        NOSTD_PANIC("Dequeue is empty!");
    }

    const T value = dequeue->data[dequeue->head];
    dequeue->size -= 1;
    if (dequeue->size == 0) {
        dequeue->head = 0;
    } else {
        dequeue->head += 1;
        if (dequeue->head == dequeue->capacity) dequeue->head = 0;
    }
    return value;
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr auto try_pop_first(Dequeue<T> *dequeue) noexcept -> Dequeue_Pop_Result<T> {
    NOSTD_ASSERT(dequeue != nullptr);
    if (dequeue->size == 0) return {};
    return {.value = pop_first(dequeue), .popped = true};
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr T pop_last(Dequeue<T> *dequeue) noexcept {
    NOSTD_ASSERT(dequeue != nullptr);
    if (dequeue->size == 0) [[unlikely]] {
        NOSTD_ASSERT(false, "Dequeue is empty!");
        NOSTD_PANIC("Dequeue is empty!");
    }

    const usize slot = detail::dequeue_slot(*dequeue, dequeue->size - 1);
    const T value    = dequeue->data[slot];
    dequeue->size -= 1;
    if (dequeue->size == 0) dequeue->head = 0;
    return value;
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr auto try_pop_last(Dequeue<T> *dequeue) noexcept -> Dequeue_Pop_Result<T> {
    NOSTD_ASSERT(dequeue != nullptr);
    if (dequeue->size == 0) return {};
    return {.value = pop_last(dequeue), .popped = true};
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr const T &min(const Dequeue<T> &dequeue) noexcept {
    static_assert(Is_Less_Comparable<T>, "min() expects the element type to support <!");
    if (dequeue.data == nullptr || dequeue.size == 0) [[unlikely]] {
        NOSTD_ASSERT(dequeue.data != nullptr && dequeue.size > 0, "min() expects a non-empty range (size: %)!", dequeue.size);
        NOSTD_PANIC("min() expects a non-empty range!");
    }

    usize best = 0;
    for (usize index = 1; index < dequeue.size; index += 1) {
        if (detail::dequeue_at(dequeue, index) < detail::dequeue_at(dequeue, best)) best = index;
    }
    return detail::dequeue_at(dequeue, best);
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr const T &max(const Dequeue<T> &dequeue) noexcept {
    static_assert(Is_Less_Comparable<T>, "max() expects the element type to support <!");
    if (dequeue.data == nullptr || dequeue.size == 0) [[unlikely]] {
        NOSTD_ASSERT(dequeue.data != nullptr && dequeue.size > 0, "max() expects a non-empty range (size: %)!", dequeue.size);
        NOSTD_PANIC("max() expects a non-empty range!");
    }

    usize best = 0;
    for (usize index = 1; index < dequeue.size; index += 1) {
        if (detail::dequeue_at(dequeue, best) < detail::dequeue_at(dequeue, index)) best = index;
    }
    return detail::dequeue_at(dequeue, best);
}

template <Is_Trivial_Value T, typename U>
[[nodiscard]] constexpr usize count(const Dequeue<T> &dequeue, const U &value) noexcept {
    static_assert(Is_Equal_Comparable<T, U>, "count() expects the element type to support ==!");
    NOSTD_ASSERT(dequeue.data != nullptr || dequeue.size == 0);

    usize found = 0;
    for (usize index = 0; index < dequeue.size; index += 1) {
        if (Default_Equal{}(detail::dequeue_at(dequeue, index), value)) found += 1;
    }
    return found;
}

template <Is_Trivial_Value T, typename U>
[[nodiscard]] constexpr bool operator==(const Dequeue<T> &left, const Dequeue<U> &right) noexcept {
    static_assert(Is_Equal_Comparable<T, U>, "operator==() expects the element types to support ==!");

    if (left.size != right.size) return false;
    for (usize index = 0; index < left.size; index += 1) {
        if (!Default_Equal{}(detail::dequeue_at(left, index), detail::dequeue_at(right, index))) return false;
    }
    return true;
}

template <Is_Trivial_Value T, typename U>
[[nodiscard]] constexpr bool operator!=(const Dequeue<T> &left, const Dequeue<U> &right) noexcept {
    return !(left == right);
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr bool is_empty(const Dequeue<T> &dequeue) noexcept {
    return dequeue.size == 0;
}

template <Is_Trivial_Value T, typename U>
[[nodiscard]] constexpr Find_Index find_index(const Dequeue<T> &dequeue, const U &needle) noexcept;

template <Is_Trivial_Value T, typename U>
[[nodiscard]] constexpr bool contains(const Dequeue<T> &dequeue, const U &needle) noexcept {
    return find_index(dequeue, needle).found;
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr T *get_first(Dequeue<T> *dequeue) noexcept {
    NOSTD_ASSERT(dequeue != nullptr);
    if (dequeue->size == 0) return nullptr;
    return dequeue->data + dequeue->head;
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr const T *get_first(const Dequeue<T> &dequeue) noexcept {
    if (dequeue.size == 0) return nullptr;
    return dequeue.data + dequeue.head;
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr T *get_last(Dequeue<T> *dequeue) noexcept {
    NOSTD_ASSERT(dequeue != nullptr);
    if (dequeue->size == 0) return nullptr;
    return dequeue->data + detail::dequeue_slot(*dequeue, dequeue->size - 1);
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr const T *get_last(const Dequeue<T> &dequeue) noexcept {
    if (dequeue.size == 0) return nullptr;
    return &detail::dequeue_at(dequeue, dequeue.size - 1);
}

// Rotates storage so the live range occupies [0, size). Logical order stays the same.
template <Is_Trivial_Value T>
[[nodiscard]] constexpr auto to_slice(Dequeue<T> *dequeue) noexcept -> Slice<T> {
    NOSTD_ASSERT(dequeue != nullptr);
    detail::move_dequeue_to_front(dequeue);
    return create_slice(dequeue->data, dequeue->size);
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr Dequeue<T>::operator Slice<T>() noexcept {
    return to_slice(this);
}

template <Is_Trivial_Value T, typename U>
[[nodiscard]] constexpr Find_Index find_index(const Dequeue<T> &dequeue, const U &needle) noexcept {
    static_assert(Is_Equal_Comparable<T, U>, "find_index() expects the element type to support ==!");
    NOSTD_ASSERT(dequeue.data != nullptr || dequeue.size == 0);

    for (usize index = 0; index < dequeue.size; index += 1) {
        if (Default_Equal{}(detail::dequeue_at(dequeue, index), needle)) return {.index = index, .found = true};
    }
    return {};
}

template <Is_Trivial_Value T>
constexpr void sort(Dequeue<T> *dequeue, Allocator allocator = get_allocator()) noexcept {
    NOSTD_ASSERT(dequeue != nullptr);
    detail::move_dequeue_to_front(dequeue);
    sort(dequeue->data, dequeue->size, allocator);
}

template <Is_Trivial_Value T, typename Less>
    requires Is_Less_Function<Less, T>
constexpr void sort(Dequeue<T> *dequeue, const Less &less, Allocator allocator = get_allocator()) noexcept {
    NOSTD_ASSERT(dequeue != nullptr);
    detail::move_dequeue_to_front(dequeue);
    sort(dequeue->data, dequeue->size, less, allocator);
}

template <Is_Trivial_Value T>
constexpr void stable_sort(Dequeue<T> *dequeue, Allocator allocator = get_allocator()) noexcept {
    NOSTD_ASSERT(dequeue != nullptr);
    detail::move_dequeue_to_front(dequeue);
    stable_sort(dequeue->data, dequeue->size, allocator);
}

template <Is_Trivial_Value T, typename Less>
    requires Is_Less_Function<Less, T>
constexpr void stable_sort(Dequeue<T> *dequeue, const Less &less, Allocator allocator = get_allocator()) noexcept {
    NOSTD_ASSERT(dequeue != nullptr);
    detail::move_dequeue_to_front(dequeue);
    stable_sort(dequeue->data, dequeue->size, less, allocator);
}

template <Is_Trivial_Value T, typename Less>
    requires Is_Less_Function<Less, T>
[[nodiscard]] constexpr bool is_sorted(const Dequeue<T> &dequeue, const Less &less) noexcept {
    NOSTD_ASSERT(dequeue.data != nullptr || dequeue.size == 0);

    for (usize index = 1; index < dequeue.size; index += 1) {
        if (less(detail::dequeue_at(dequeue, index), detail::dequeue_at(dequeue, index - 1))) return false;
    }
    return true;
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr bool is_sorted(const Dequeue<T> &dequeue) noexcept {
    static_assert(Is_Less_Comparable<T>, "is_sorted() expects the element type to support <!");
    return is_sorted(dequeue, detail::Sort_Less_Than{});
}

template <Is_Character Char, Is_Trivial_Value T>
constexpr void format_one(Basic_Format_Buffer<Char> *buffer, const Dequeue<T> &value) noexcept {
    NOSTD_ASSERT(buffer != nullptr);

    append(buffer, static_cast<Char>('['));
    for (usize index = 0; index < value.size; index += 1) {
        if (index > 0) append_ascii(buffer, ", ");
        format_argument(buffer, detail::dequeue_at(value, index));
    }
    append(buffer, static_cast<Char>(']'));
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr u64 hash(const Dequeue<T> &dequeue) noexcept {
    return detail::hash_dequeue(dequeue);
}

} // namespace nostd
