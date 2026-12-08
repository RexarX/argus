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
inline constexpr usize ARRAY_MIN_CAPACITY = 8;

template <Is_Trivial_Value T>
struct Array {
    T *data             = nullptr;
    usize size          = 0;
    usize capacity      = 0;
    // Empty until init() or the first growing call, which stores get_allocator().
    Allocator allocator;

    [[nodiscard]] constexpr T &operator[](usize index) noexcept;
    [[nodiscard]] constexpr const T &operator[](usize index) const noexcept;
    [[nodiscard]] constexpr operator Slice<T>() noexcept;
    [[nodiscard]] constexpr operator Slice<const T>() const noexcept;
};

template <Is_Trivial_Value T, usize N>
struct Static_Array {
    static_assert(N > 0, "Static_Array capacity must be greater than 0!");

    T data[N]  = {};
    usize size = 0;

    [[nodiscard]] constexpr T &operator[](usize index) noexcept;
    [[nodiscard]] constexpr const T &operator[](usize index) const noexcept;
    [[nodiscard]] constexpr operator Slice<T>() noexcept;
    [[nodiscard]] constexpr operator Slice<const T>() const noexcept;
};

template <Is_Trivial_Value T>
struct Array_Pop_Result {
    T value     = {};
    bool popped = false;
};

template <Is_Trivial_Value T>
[[nodiscard]] constexpr T &Array<T>::operator[](usize index) noexcept {
    NOSTD_ASSERT(data != nullptr);
    if (index >= size) [[unlikely]] {
        NOSTD_ASSERT(false, "Array index (%) is out of bounds (size: %)!", index, size);
        NOSTD_PANIC("Array index is out of bounds!");
    }
    return data[index];
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr const T &Array<T>::operator[](usize index) const noexcept {
    NOSTD_ASSERT(data != nullptr);
    if (index >= size) [[unlikely]] {
        NOSTD_ASSERT(false, "Array index (%) is out of bounds (size: %)!", index, size);
        NOSTD_PANIC("Array index is out of bounds!");
    }
    return data[index];
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr Array<T>::operator Slice<T>() noexcept {
    return create_slice(data, size);
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr Array<T>::operator Slice<const T>() const noexcept {
    return create_slice(static_cast<const T *>(data), size);
}

template <Is_Trivial_Value T, usize N>
[[nodiscard]] constexpr T &Static_Array<T, N>::operator[](usize index) noexcept {
    if (index >= size) [[unlikely]] {
        NOSTD_ASSERT(false, "Array index (%) is out of bounds (size: %)!", index, size);
        NOSTD_PANIC("Array index is out of bounds!");
    }
    return data[index];
}

template <Is_Trivial_Value T, usize N>
[[nodiscard]] constexpr const T &Static_Array<T, N>::operator[](usize index) const noexcept {
    if (index >= size) [[unlikely]] {
        NOSTD_ASSERT(false, "Array index (%) is out of bounds (size: %)!", index, size);
        NOSTD_PANIC("Array index is out of bounds!");
    }
    return data[index];
}

template <Is_Trivial_Value T, usize N>
[[nodiscard]] constexpr Static_Array<T, N>::operator Slice<T>() noexcept {
    return create_slice(data, size);
}

template <Is_Trivial_Value T, usize N>
[[nodiscard]] constexpr Static_Array<T, N>::operator Slice<const T>() const noexcept {
    return create_slice(static_cast<const T *>(data), size);
}

namespace detail {

// At compile time the allocator is left empty. any_* ignores it and uses new/delete.
template <Is_Trivial_Value T>
constexpr void remember_allocator(::nostd::Array<T> *array) noexcept {
    if (is_valid(array->allocator)) [[likely]] {
        return;
    }
    if consteval {
        return;
    }
    array->allocator = get_allocator();
    NOSTD_ASSERT(is_valid(array->allocator));
}

template <Is_Trivial_Value T>
constexpr void reserve_extra(::nostd::Array<T> *array, usize extra) noexcept;

} // namespace detail

template <Is_Trivial_Value T>
constexpr void reserve(Array<T> *array, usize capacity) noexcept;

template <Is_Trivial_Value T, typename U>
    requires Is_Same<Remove_Const_Type<U>, T>
constexpr void append(Array<T> *array, Slice<U> values) noexcept;

// At compile time `allocator` is ignored and storage comes from new/delete.
template <Is_Trivial_Value T>
constexpr void init(Array<T> *array, usize capacity = 0, Allocator allocator = get_allocator()) noexcept {
    NOSTD_ASSERT(array != nullptr);
    NOSTD_ASSERT(array->data == nullptr, "Array is already initialized!");
    if !consteval {
        NOSTD_ASSERT(is_valid(allocator));
    }

    array->size      = 0;
    array->capacity  = 0;
    array->allocator = allocator;
    if (capacity > 0) reserve(array, capacity);
}

// At compile time `allocator` is ignored and storage comes from new/delete.
template <Is_Trivial_Value T>
constexpr void init_with_allocator(Array<T> *array, Allocator allocator = get_allocator()) noexcept {
    NOSTD_ASSERT(array != nullptr);
    NOSTD_ASSERT(array->data == nullptr, "Array is already initialized!");
    if !consteval {
        NOSTD_ASSERT(is_valid(allocator));
    }

    init(array, 0, allocator);
}

// At compile time `allocator` is ignored and storage comes from new/delete.
template <Is_Trivial_Value T>
[[nodiscard]] constexpr auto create_array(Slice<const T> values, Allocator allocator = get_allocator()) noexcept -> Array<T> {
    Array<T> array{};
    init(&array, values.size, allocator);
    append(&array, values);
    return array;
}

// At compile time the stored allocator is ignored and storage comes from new/delete.
template <Is_Trivial_Value T>
constexpr void destroy(Array<T> *array) noexcept {
    NOSTD_ASSERT(array != nullptr);

    if (array->data != nullptr) {
        if !consteval {
            NOSTD_ASSERT(is_valid(array->allocator));
        }
        any_free_array(array->allocator, array->data);
    }
    array->data      = nullptr;
    array->size      = 0;
    array->capacity  = 0;
    array->allocator = {};
}

template <Is_Trivial_Value T>
constexpr void clear(Array<T> *array) noexcept {
    NOSTD_ASSERT(array != nullptr);
    array->size = 0;
}

// At compile time the stored allocator is ignored and storage comes from new/delete.
template <Is_Trivial_Value T>
[[nodiscard]] constexpr bool try_reserve(Array<T> *array, usize capacity) noexcept {
    NOSTD_ASSERT(array != nullptr);
    NOSTD_ASSERT(array->size <= array->capacity);
    if (capacity <= array->capacity) return true;

    detail::remember_allocator(array);
    T *memory = any_resize_array(array->allocator, array->data, array->capacity, capacity);
    if (memory == nullptr) [[unlikely]] {
        return false;
    }

    array->data     = memory;
    array->capacity = capacity;
    return true;
}

template <Is_Trivial_Value T>
constexpr void reserve(Array<T> *array, usize capacity) noexcept {
    if (try_reserve(array, capacity)) [[likely]] {
        return;
    }
    NOSTD_PANIC("Array allocation failed!");
}

// Drops spare capacity. Size 0 frees the buffer and keeps the allocator.
template <Is_Trivial_Value T>
[[nodiscard]] constexpr bool try_shrink_to_fit(Array<T> *array) noexcept {
    NOSTD_ASSERT(array != nullptr);
    NOSTD_ASSERT(array->size <= array->capacity);
    if (array->capacity == array->size) return true;

    detail::remember_allocator(array);
    if (array->size == 0) {
        any_free_array(array->allocator, array->data);
        array->data     = nullptr;
        array->capacity = 0;
        return true;
    }

    T *memory = any_resize_array(array->allocator, array->data, array->capacity, array->size);
    if (memory == nullptr) [[unlikely]] {
        return false;
    }

    array->data     = memory;
    array->capacity = array->size;
    return true;
}

template <Is_Trivial_Value T>
constexpr void shrink_to_fit(Array<T> *array) noexcept {
    if (try_shrink_to_fit(array)) [[likely]] {
        return;
    }
    NOSTD_PANIC("Array allocation failed!");
}

template <Is_Trivial_Value T>
constexpr void resize(Array<T> *array, usize size) noexcept {
    NOSTD_ASSERT(array != nullptr);

    if (size > array->capacity) reserve(array, grow_capacity(array->capacity, size, ARRAY_MIN_CAPACITY));
    if (size > array->size) fill(array->data + array->size, T{}, size - array->size);
    array->size = size;
}

namespace detail {

template <Is_Trivial_Value T>
constexpr void reserve_extra(::nostd::Array<T> *array, usize extra) noexcept {
    usize required = 0;
    if (!try_add(&required, array->size, extra)) [[unlikely]] {
        NOSTD_ASSERT(false, "Array size overflow: size (%) + extra (%)!", array->size, extra);
        NOSTD_PANIC("Array size overflow!");
    }

    if (required <= array->capacity) [[likely]] {
        return;
    }
    reserve(array, grow_capacity(array->capacity, required, ARRAY_MIN_CAPACITY));
}

} // namespace detail

template <Is_Trivial_Value T>
constexpr void append(Array<T> *array, const T &value) noexcept {
    NOSTD_ASSERT(array != nullptr);

    // Copy first. `value` may point into this array, and growing frees that storage.
    const T saved = value;
    detail::reserve_extra(array, 1);
    array->data[array->size] = saved;
    array->size += 1;
}

// At compile time the stored allocator is ignored and storage comes from new/delete.
template <Is_Trivial_Value T, typename U>
    requires Is_Same<Remove_Const_Type<U>, T>
constexpr void append(Array<T> *array, Slice<U> values) noexcept {
    NOSTD_ASSERT(array != nullptr);
    NOSTD_ASSERT(values.data != nullptr || values.size == 0);
    if (values.size == 0) [[unlikely]] {
        return;
    }
    usize bytes = 0;
    if (!try_multiply(&bytes, values.size, sizeof(T))) [[unlikely]] {
        NOSTD_ASSERT(false, "Array count (%) is too large for element size (%)!", values.size, sizeof(T));
        NOSTD_PANIC("Array count is too large for element size!");
    }

    const bool overlaps = elements_overlap(array->data, array->capacity, values.data, values.size);
    if (overlaps) [[unlikely]] {
        if (array->size <= array->capacity && values.size <= array->capacity - array->size) {
            move(array->data + array->size, values.data, values.size);
            array->size += values.size;
            return;
        }

        detail::remember_allocator(array);
        T *owned = any_allocate_array<T>(array->allocator, values.size);
        if (owned == nullptr) [[unlikely]] {
            NOSTD_PANIC("Array allocation failed!");
        }
        copy(owned, values.data, values.size);

        detail::reserve_extra(array, values.size);
        copy(array->data + array->size, owned, values.size);
        array->size += values.size;
        any_free_array(array->allocator, owned);
        return;
    }

    detail::reserve_extra(array, values.size);
    copy(array->data + array->size, values.data, values.size);
    array->size += values.size;
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr T *append_uninitialized(Array<T> *array, usize count) noexcept {
    NOSTD_ASSERT(array != nullptr);
    if (count == 0) [[unlikely]] {
        if (array->data == nullptr) return nullptr;
        return array->data + array->size;
    }

    detail::reserve_extra(array, count);
    T *result = array->data + array->size;
    array->size += count;
    return result;
}

template <Is_Trivial_Value T>
constexpr void insert(Array<T> *array, usize index, const T &value) noexcept {
    NOSTD_ASSERT(array != nullptr);
    if (index > array->size) [[unlikely]] {
        NOSTD_ASSERT(false, "Array index (%) is out of bounds (size: %)!", index, array->size);
        NOSTD_PANIC("Array index is out of bounds!");
    }

    const T saved = value;
    detail::reserve_extra(array, 1);
    shift(array->data + index, array->size - index, 1);
    array->data[index] = saved;
    array->size += 1;
}

template <Is_Trivial_Value T>
constexpr void remove_ordered(Array<T> *array, usize index) noexcept {
    NOSTD_ASSERT(array != nullptr);
    if (array->size == 0 || index >= array->size) [[unlikely]] {
        NOSTD_ASSERT(false, "Array index (%) is out of bounds (size: %)!", index, array->size);
        NOSTD_PANIC("Array index is out of bounds!");
    }

    shift(array->data + index + 1, array->size - index - 1, -1);
    array->size -= 1;
}

template <Is_Trivial_Value T>
constexpr void remove_unordered(Array<T> *array, usize index) noexcept {
    NOSTD_ASSERT(array != nullptr);
    if (array->size == 0 || index >= array->size) [[unlikely]] {
        NOSTD_ASSERT(false, "Array index (%) is out of bounds (size: %)!", index, array->size);
        NOSTD_PANIC("Array index is out of bounds!");
    }

    array->size -= 1;
    array->data[index] = array->data[array->size];
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr T pop(Array<T> *array) noexcept {
    NOSTD_ASSERT(array != nullptr);
    if (array->size == 0) [[unlikely]] {
        NOSTD_ASSERT(false, "Array is empty!");
        NOSTD_PANIC("Array is empty!");
    }

    array->size -= 1;
    return array->data[array->size];
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr auto try_pop(Array<T> *array) noexcept -> Array_Pop_Result<T> {
    NOSTD_ASSERT(array != nullptr);
    if (array->size == 0) return {};
    return {.value = pop(array), .popped = true};
}

template <Is_Trivial_Value T, usize N>
constexpr void clear(Static_Array<T, N> *array) noexcept {
    NOSTD_ASSERT(array != nullptr);
    array->size = 0;
}

template <Is_Trivial_Value T, usize N>
constexpr void resize(Static_Array<T, N> *array, usize size) noexcept {
    NOSTD_ASSERT(array != nullptr);
    if (size > N) [[unlikely]] {
        NOSTD_ASSERT(false, "New array size (%) exceeds capacity (%)!", size, N);
        NOSTD_PANIC("New array size exceeds capacity!");
    }

    if (size > array->size) fill(array->data + array->size, T{}, size - array->size);
    array->size = size;
}

template <Is_Trivial_Value T, usize N>
[[nodiscard]] constexpr bool try_append(Static_Array<T, N> *array, const T &value) noexcept {
    NOSTD_ASSERT(array != nullptr);
    if (array->size >= N) [[unlikely]] {
        return false;
    }

    array->data[array->size] = value;
    array->size += 1;
    return true;
}

template <Is_Trivial_Value T, usize N, typename U>
    requires Is_Same<Remove_Const_Type<U>, T>
[[nodiscard]] constexpr bool try_append(Static_Array<T, N> *array, Slice<U> values) noexcept {
    NOSTD_ASSERT(array != nullptr);
    NOSTD_ASSERT(values.data != nullptr || values.size == 0);
    NOSTD_ASSERT(array->size <= N, "Array size (%) exceeds capacity (%)!", array->size, N);
    if (values.size == 0) [[unlikely]] {
        return true;
    }
    if (values.size > N - array->size) [[unlikely]] {
        return false;
    }

    usize bytes = 0;
    if (!try_multiply(&bytes, values.size, sizeof(T))) [[unlikely]] {
        return false;
    }

    if (elements_overlap(array->data + array->size, values.size, values.data, values.size)) {
        move(array->data + array->size, values.data, values.size);
    } else {
        copy(array->data + array->size, values.data, values.size);
    }
    array->size += values.size;
    return true;
}

template <Is_Trivial_Value T, usize N>
constexpr void append(Static_Array<T, N> *array, const T &value) noexcept {
    if (try_append(array, value)) [[likely]] {
        return;
    }
    NOSTD_ASSERT(false, "Array is already full (size: %)!", N);
    NOSTD_PANIC("Array is already full!");
}

template <Is_Trivial_Value T, usize N, typename U>
    requires Is_Same<Remove_Const_Type<U>, T>
constexpr void append(Static_Array<T, N> *array, Slice<U> values) noexcept {
    if (try_append(array, values)) [[likely]] {
        return;
    }
    NOSTD_ASSERT(false, "Cannot append '%' elements to the array (size: %, capacity: %)!", values.size, array->size, N);
    NOSTD_PANIC("Cannot append elements to the array!");
}

template <Is_Trivial_Value T, usize N>
[[nodiscard]] constexpr T *append_uninitialized(Static_Array<T, N> *array, usize count) noexcept {
    NOSTD_ASSERT(array != nullptr);
    NOSTD_ASSERT(array->size <= N, "Array size (%) exceeds capacity (%)!", array->size, N);
    if (count > N - array->size) [[unlikely]] {
        NOSTD_ASSERT(false, "Cannot append '%' elements to the array (size: %, capacity: %)!", count, array->size, N);
        NOSTD_PANIC("Cannot append elements to the array!");
    }

    T *result = array->data + array->size;
    array->size += count;
    return result;
}

template <Is_Trivial_Value T, usize N>
constexpr void insert(Static_Array<T, N> *array, usize index, const T &value) noexcept {
    NOSTD_ASSERT(array != nullptr);
    NOSTD_ASSERT(array->size <= N, "Array size (%) exceeds capacity (%)!", array->size, N);
    if (index > array->size) [[unlikely]] {
        NOSTD_ASSERT(false, "Array index (%) is out of bounds (size: %)!", index, array->size);
        NOSTD_PANIC("Array index is out of bounds!");
    }
    if (array->size >= N) [[unlikely]] {
        NOSTD_ASSERT(false, "Array is already full (size: %)!", array->size);
        NOSTD_PANIC("Array is already full!");
    }

    const T saved = value;
    shift(array->data + index, array->size - index, 1);
    array->data[index] = saved;
    array->size += 1;
}

template <Is_Trivial_Value T, usize N>
constexpr void remove_ordered(Static_Array<T, N> *array, usize index) noexcept {
    NOSTD_ASSERT(array != nullptr);
    if (array->size == 0 || index >= array->size) [[unlikely]] {
        NOSTD_ASSERT(false, "Array index (%) is out of bounds (size: %)!", index, array->size);
        NOSTD_PANIC("Array index is out of bounds!");
    }

    shift(array->data + index + 1, array->size - index - 1, -1);
    array->size -= 1;
}

template <Is_Trivial_Value T, usize N>
constexpr void remove_unordered(Static_Array<T, N> *array, usize index) noexcept {
    NOSTD_ASSERT(array != nullptr);
    if (array->size == 0 || index >= array->size) [[unlikely]] {
        NOSTD_ASSERT(false, "Array index (%) is out of bounds (size: %)!", index, array->size);
        NOSTD_PANIC("Array index is out of bounds!");
    }

    array->size -= 1;
    array->data[index] = array->data[array->size];
}

template <Is_Trivial_Value T, usize N>
[[nodiscard]] constexpr T pop(Static_Array<T, N> *array) noexcept {
    NOSTD_ASSERT(array != nullptr);
    if (array->size == 0) [[unlikely]] {
        NOSTD_ASSERT(false, "Array is empty!");
        NOSTD_PANIC("Array is empty!");
    }

    array->size -= 1;
    return array->data[array->size];
}

template <Is_Trivial_Value T, usize N>
[[nodiscard]] constexpr auto try_pop(Static_Array<T, N> *array) noexcept -> Array_Pop_Result<T> {
    NOSTD_ASSERT(array != nullptr);
    if (array->size == 0) return {};
    return {.value = pop(array), .popped = true};
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr const T &min(const Array<T> &array) noexcept {
    return min(array.data, array.size);
}

template <Is_Trivial_Value T, usize N>
[[nodiscard]] constexpr const T &min(const Static_Array<T, N> &array) noexcept {
    return min(array.data, array.size);
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr const T &max(const Array<T> &array) noexcept {
    return max(array.data, array.size);
}

template <Is_Trivial_Value T, usize N>
[[nodiscard]] constexpr const T &max(const Static_Array<T, N> &array) noexcept {
    return max(array.data, array.size);
}

template <Is_Trivial_Value T, typename U>
[[nodiscard]] constexpr usize count(const Array<T> &array, const U &value) noexcept {
    return count(array.data, array.size, value);
}

template <Is_Trivial_Value T, usize N, typename U>
[[nodiscard]] constexpr usize count(const Static_Array<T, N> &array, const U &value) noexcept {
    return count(array.data, array.size, value);
}

template <Is_Trivial_Value T, typename U>
[[nodiscard]] constexpr bool operator==(const Array<T> &left, const Array<U> &right) noexcept {
    return ranges_equal(left.data, left.size, right.data, right.size);
}

template <Is_Trivial_Value T, typename U>
[[nodiscard]] constexpr bool operator!=(const Array<T> &left, const Array<U> &right) noexcept {
    return !(left == right);
}

template <Is_Trivial_Value T, usize N, typename U, usize M>
[[nodiscard]] constexpr bool operator==(
        const Static_Array<T, N> &left,
        const Static_Array<U, M> &right) noexcept {
    return ranges_equal(left.data, left.size, right.data, right.size);
}

template <Is_Trivial_Value T, usize N, typename U, usize M>
[[nodiscard]] constexpr bool operator!=(
        const Static_Array<T, N> &left,
        const Static_Array<U, M> &right) noexcept {
    return !(left == right);
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr bool is_empty(const Array<T> &array) noexcept {
    return array.size == 0;
}

template <Is_Trivial_Value T, usize N>
[[nodiscard]] constexpr bool is_empty(const Static_Array<T, N> &array) noexcept {
    return array.size == 0;
}

template <Is_Trivial_Value T, usize N>
[[nodiscard]] constexpr bool is_full(const Static_Array<T, N> &array) noexcept {
    return array.size >= N;
}

template <Is_Trivial_Value T, typename U>
[[nodiscard]] constexpr bool contains(const Array<T> &array, const U &needle) noexcept {
    return contains(array.data, array.size, needle);
}

template <Is_Trivial_Value T, usize N, typename U>
[[nodiscard]] constexpr bool contains(const Static_Array<T, N> &array, const U &needle) noexcept {
    return contains(array.data, array.size, needle);
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr T *try_get(Array<T> *array, usize index) noexcept {
    NOSTD_ASSERT(array != nullptr);
    if (index >= array->size) return nullptr;
    NOSTD_ASSERT(array->data != nullptr);
    return array->data + index;
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr const T *try_get(const Array<T> &array, usize index) noexcept {
    if (index >= array.size) return nullptr;
    NOSTD_ASSERT(array.data != nullptr);
    return array.data + index;
}

template <Is_Trivial_Value T, usize N>
[[nodiscard]] constexpr T *try_get(Static_Array<T, N> *array, usize index) noexcept {
    NOSTD_ASSERT(array != nullptr);
    if (index >= array->size) return nullptr;
    return array->data + index;
}

template <Is_Trivial_Value T, usize N>
[[nodiscard]] constexpr const T *try_get(const Static_Array<T, N> &array, usize index) noexcept {
    if (index >= array.size) return nullptr;
    return array.data + index;
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr T *get_last(Array<T> *array) noexcept {
    NOSTD_ASSERT(array != nullptr);
    if (array->size == 0) return nullptr;
    return array->data + array->size - 1;
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr const T *get_last(const Array<T> &array) noexcept {
    if (array.size == 0) return nullptr;
    return array.data + array.size - 1;
}

template <Is_Trivial_Value T, usize N>
[[nodiscard]] constexpr T *get_last(Static_Array<T, N> *array) noexcept {
    NOSTD_ASSERT(array != nullptr);
    if (array->size == 0) return nullptr;
    return array->data + array->size - 1;
}

template <Is_Trivial_Value T, usize N>
[[nodiscard]] constexpr const T *get_last(const Static_Array<T, N> &array) noexcept {
    if (array.size == 0) return nullptr;
    return array.data + array.size - 1;
}

template <Is_Trivial_Value T, usize N>
[[nodiscard]] constexpr usize get_capacity(const Static_Array<T, N> &) noexcept {
    return N;
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr auto to_slice(Array<T> *array) noexcept -> Slice<T> {
    NOSTD_ASSERT(array != nullptr);
    return create_slice(array->data, array->size);
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr auto to_slice(const Array<T> &array) noexcept -> Slice<const T> {
    return create_slice(static_cast<const T *>(array.data), array.size);
}

template <Is_Trivial_Value T, usize N>
[[nodiscard]] constexpr auto to_slice(Static_Array<T, N> *array) noexcept -> Slice<T> {
    NOSTD_ASSERT(array != nullptr);
    return create_slice(array->data, array->size);
}

template <Is_Trivial_Value T, usize N>
[[nodiscard]] constexpr auto to_slice(const Static_Array<T, N> &array) noexcept -> Slice<const T> {
    return create_slice(array.data, array.size);
}

template <Is_Trivial_Value T, typename U>
[[nodiscard]] constexpr Find_Index find_index(const Array<T> &array, const U &needle) noexcept {
    return find_index(create_slice(array.data, array.size), needle);
}

template <Is_Trivial_Value T, usize N, typename U>
[[nodiscard]] constexpr Find_Index find_index(const Static_Array<T, N> &array, const U &needle) noexcept {
    return find_index(create_slice(array.data, array.size), needle);
}

// Range-for requires begin() and end() to take the range by reference.
template <Is_Trivial_Value T>
[[nodiscard]] constexpr T *begin(Array<T> &array) noexcept {
    NOSTD_ASSERT(array.data != nullptr || array.size == 0);
    return array.data;
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr const T *begin(const Array<T> &array) noexcept {
    NOSTD_ASSERT(array.data != nullptr || array.size == 0);
    return array.data;
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr T *end(Array<T> &array) noexcept {
    NOSTD_ASSERT(array.data != nullptr || array.size == 0);
    if (array.data == nullptr) return nullptr;
    return array.data + array.size;
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr const T *end(const Array<T> &array) noexcept {
    NOSTD_ASSERT(array.data != nullptr || array.size == 0);
    if (array.data == nullptr) return nullptr;
    return array.data + array.size;
}

template <Is_Trivial_Value T, usize N>
[[nodiscard]] constexpr T *begin(Static_Array<T, N> &array) noexcept {
    return array.data;
}

template <Is_Trivial_Value T, usize N>
[[nodiscard]] constexpr const T *begin(const Static_Array<T, N> &array) noexcept {
    return array.data;
}

template <Is_Trivial_Value T, usize N>
[[nodiscard]] constexpr T *end(Static_Array<T, N> &array) noexcept {
    return array.data + array.size;
}

template <Is_Trivial_Value T, usize N>
[[nodiscard]] constexpr const T *end(const Static_Array<T, N> &array) noexcept {
    return array.data + array.size;
}

template <Is_Trivial_Value T>
constexpr void sort(Array<T> *array, Allocator allocator = get_allocator()) noexcept {
    NOSTD_ASSERT(array != nullptr);
    sort(array->data, array->size, allocator);
}

template <Is_Trivial_Value T, typename Less>
    requires Is_Less_Function<Less, T>
constexpr void sort(Array<T> *array, const Less &less, Allocator allocator = get_allocator()) noexcept {
    NOSTD_ASSERT(array != nullptr);
    sort(array->data, array->size, less, allocator);
}

template <Is_Trivial_Value T, usize N>
constexpr void sort(Static_Array<T, N> *array, Allocator allocator = get_allocator()) noexcept {
    NOSTD_ASSERT(array != nullptr);
    sort(array->data, array->size, allocator);
}

template <Is_Trivial_Value T, usize N, typename Less>
    requires Is_Less_Function<Less, T>
constexpr void sort(Static_Array<T, N> *array, const Less &less, Allocator allocator = get_allocator()) noexcept {
    NOSTD_ASSERT(array != nullptr);
    sort(array->data, array->size, less, allocator);
}

template <Is_Trivial_Value T>
constexpr void stable_sort(Array<T> *array, Allocator allocator = get_allocator()) noexcept {
    NOSTD_ASSERT(array != nullptr);
    stable_sort(array->data, array->size, allocator);
}

template <Is_Trivial_Value T, typename Less>
    requires Is_Less_Function<Less, T>
constexpr void stable_sort(Array<T> *array, const Less &less, Allocator allocator = get_allocator()) noexcept {
    NOSTD_ASSERT(array != nullptr);
    stable_sort(array->data, array->size, less, allocator);
}

template <Is_Trivial_Value T, usize N>
constexpr void stable_sort(Static_Array<T, N> *array, Allocator allocator = get_allocator()) noexcept {
    NOSTD_ASSERT(array != nullptr);
    stable_sort(array->data, array->size, allocator);
}

template <Is_Trivial_Value T, usize N, typename Less>
    requires Is_Less_Function<Less, T>
constexpr void stable_sort(Static_Array<T, N> *array, const Less &less, Allocator allocator = get_allocator()) noexcept {
    NOSTD_ASSERT(array != nullptr);
    stable_sort(array->data, array->size, less, allocator);
}

template <Is_Trivial_Value T>
[[nodiscard]] constexpr bool is_sorted(const Array<T> &array) noexcept {
    return is_sorted(array.data, array.size);
}

template <Is_Trivial_Value T, typename Less>
    requires Is_Less_Function<Less, T>
[[nodiscard]] constexpr bool is_sorted(const Array<T> &array, const Less &less) noexcept {
    return is_sorted(array.data, array.size, less);
}

template <Is_Trivial_Value T, usize N>
[[nodiscard]] constexpr bool is_sorted(const Static_Array<T, N> &array) noexcept {
    return is_sorted(array.data, array.size);
}

template <Is_Trivial_Value T, usize N, typename Less>
    requires Is_Less_Function<Less, T>
[[nodiscard]] constexpr bool is_sorted(const Static_Array<T, N> &array, const Less &less) noexcept {
    return is_sorted(array.data, array.size, less);
}

template <Is_Character Char, Is_Trivial_Value T>
constexpr void format_one(Basic_Format_Buffer<Char> *buffer, const Array<T> &value) noexcept {
    format_array(buffer, value.data, value.size);
}

template <Is_Character Char, Is_Trivial_Value T, usize N>
constexpr void format_one(Basic_Format_Buffer<Char> *buffer, const Static_Array<T, N> &value) noexcept {
    format_array(buffer, value.data, value.size);
}

// The occupied elements, not the capacity or the allocator.
template <Is_Trivial_Value T>
[[nodiscard]] constexpr u64 hash(const Array<T> &array) noexcept {
    return hash_range(array.data, array.size);
}

template <Is_Trivial_Value T, usize N>
[[nodiscard]] constexpr u64 hash(const Static_Array<T, N> &array) noexcept {
    return hash_range(array.data, array.size);
}

} // namespace nostd
