#pragma once

#include <nostd/assert.hpp>
#include <nostd/checked.hpp>
#include <nostd/mem/common.hpp>
#include <nostd/meta.hpp>
#include <nostd/panic.hpp>
#include <nostd/types.hpp>

namespace nostd {

// Copies `count` elements. Overlapping ranges are not safe; use move.
template <Is_Trivial_Value T>
constexpr void copy(T *destination, const T *source, usize count) noexcept {
    NOSTD_ASSERT(destination != nullptr);
    NOSTD_ASSERT(source != nullptr);
    if (count == 0) [[unlikely]] {
        return;
    }

    if consteval {
        for (usize index = 0; index < count; index += 1) {
            destination[index] = source[index];
        }
        return;
    }
    usize byte_count = 0;
    if (!try_multiply(&byte_count, count, sizeof(T))) [[unlikely]] {
        NOSTD_ASSERT(false, "Count (%) is too large for element size (%)!", count, sizeof(T));
        NOSTD_PANIC("Count is too large for element size!");
    }
    copy_memory(destination, source, byte_count);
}

// Overlapping ranges are safe. At compile time, direction is chosen with `==`.
// `<` is not a constant expression for pointers into different objects.
template <Is_Trivial_Value T>
constexpr void move(T *destination, const T *source, usize count) noexcept {
    if (count == 0 || destination == source) [[unlikely]] {
        return;
    }
    NOSTD_ASSERT(destination != nullptr);
    NOSTD_ASSERT(source != nullptr);

    if consteval {
        bool backward = false;
        for (usize index = 1; index < count; index += 1) {
            if (source + index == destination) {
                backward = true;
                break;
            }
        }
        if (backward) {
            usize index = count;
            while (index > 0) {
                index -= 1;
                destination[index] = source[index];
            }
        } else {
            for (usize index = 0; index < count; index += 1) {
                destination[index] = source[index];
            }
        }
        return;
    }
    usize byte_count = 0;
    if (!try_multiply(&byte_count, count, sizeof(T))) [[unlikely]] {
        NOSTD_ASSERT(false, "Count (%) is too large for element size (%)!", count, sizeof(T));
        NOSTD_PANIC("Count is too large for element size!");
    }
    move_memory(destination, source, byte_count);
}

// Writes `value` into `count` elements. An all-zero value is a byte fill at run time.
template <Is_Trivial_Value T>
constexpr void fill(T *data, const T &value, usize count) noexcept {
    NOSTD_ASSERT(data != nullptr);
    if (count == 0) [[unlikely]] {
        return;
    }

    const T stored = value;
    if consteval {
        for (usize index = 0; index < count; index += 1) {
            data[index] = stored;
        }
        return;
    }

    usize byte_count = 0;
    if (!try_multiply(&byte_count, count, sizeof(T))) [[unlikely]] {
        NOSTD_ASSERT(false, "Count (%) is too large for element size (%)!", count, sizeof(T));
        NOSTD_PANIC("Count is too large for element size!");
    }
    const auto *bytes = reinterpret_cast<const u8 *>(&stored);
    bool zero         = true;
    for (usize index = 0; index < sizeof(T); index += 1) {
        if (bytes[index] != 0) {
            zero = false;
            break;
        }
    }
    if (zero) {
        fill_memory(data, 0, byte_count);
        return;
    }
    for (usize index = 0; index < count; index += 1) {
        data[index] = stored;
    }
}

// Slides `count` elements by `distance`. Positive distance moves toward higher indices.
// Vacated elements are left unchanged.
template <Is_Trivial_Value T>
constexpr void shift(T *data, usize count, ssize distance) noexcept {
    NOSTD_ASSERT(data != nullptr);
    if (count == 0 || distance == 0) [[unlikely]] {
        return;
    }

    if (distance > 0) {
        move(data + static_cast<usize>(distance), data, count);
    } else {
        move(data - static_cast<usize>(-distance), data, count);
    }
}

// Exchanges the values at two addresses. The same address is a no-op.
template <Is_Trivial_Value T>
constexpr void swap(T *left, T *right) noexcept {
    NOSTD_ASSERT(left != nullptr);
    NOSTD_ASSERT(right != nullptr);
    if (left == right) [[unlikely]] {
        return;
    }

    const T saved = *left;
    *left         = *right;
    *right        = saved;
}

// Exchanges `count` elements. Pair i is left[i] with right[i], walking forward.
template <Is_Trivial_Value T>
constexpr void swap(T *left, T *right, usize count) noexcept {
    NOSTD_ASSERT(left != nullptr || count == 0);
    NOSTD_ASSERT(right != nullptr || count == 0);
    if (count == 0 || left == right) [[unlikely]] {
        return;
    }

    for (usize index = 0; index < count; index += 1) {
        swap(left + index, right + index);
    }
}

template <Is_Trivial_Value T>
constexpr void reverse(T *data, usize count) noexcept {
    NOSTD_ASSERT(data != nullptr || count == 0);

    usize left  = 0;
    usize right = count;
    while (left + 1 < right) {
        right -= 1;
        swap(data + left, data + right);
        left += 1;
    }
}

// Empty ranges panic. The result refers to an element of `data`.
template <typename T>
[[nodiscard]] constexpr const T &min(const T *data, usize size) noexcept {
    static_assert(Is_Less_Comparable<T>, "min() expects the element type to support <!");
    if (data == nullptr || size == 0) [[unlikely]] {
        NOSTD_ASSERT(data != nullptr && size > 0, "min() expects a non-empty range (size: %)!", size);
        NOSTD_PANIC("min() expects a non-empty range!");
    }

    const T *best = data;
    for (usize index = 1; index < size; index += 1) {
        if (data[index] < *best) best = data + index;
    }
    return *best;
}

// Empty ranges panic. The result refers to an element of `data`.
template <typename T>
[[nodiscard]] constexpr const T &max(const T *data, usize size) noexcept {
    static_assert(Is_Less_Comparable<T>, "max() expects the element type to support <!");
    if (data == nullptr || size == 0) [[unlikely]] {
        NOSTD_ASSERT(data != nullptr && size > 0, "max() expects a non-empty range (size: %)!", size);
        NOSTD_PANIC("max() expects a non-empty range!");
    }

    const T *best = data;
    for (usize index = 1; index < size; index += 1) {
        if (*best < data[index]) best = data + index;
    }
    return *best;
}

struct Find_Index {
    usize index = 0;
    bool  found = false;
};

// Equal{}(left, right) is the element comparison. The second type can differ
// from the first when the two values support ==.
template <typename Equal, typename T, typename U = T>
concept Is_Equal_Function =
        Is_Default_Constructible<Equal> &&
        requires(const Equal &equal, const Remove_CVRef_Type<T> &left, const Remove_CVRef_Type<U> &right) {
            static_cast<bool>(equal(left, right));
        };

struct Default_Equal {
    template <typename T, typename U>
    [[nodiscard]] constexpr bool operator()(const T &left, const U &right) const noexcept {
        return left == right;
    }
};

namespace detail {

template <typename T, typename U>
[[nodiscard]] constexpr bool matches_at(
        const T *data,
        usize index,
        const U *needle,
        usize needle_size) noexcept {
    for (usize offset = 0; offset < needle_size; offset += 1) {
        if (!Default_Equal{}(data[index + offset], needle[offset])) return false;
    }
    return true;
}

} // namespace detail

template <typename T, typename U>
[[nodiscard]] constexpr Find_Index find_index(
        const T *data,
        usize size,
        const U *needle,
        usize needle_size,
        usize start = 0) noexcept {
    static_assert(Is_Equal_Comparable<T, U>, "find_index() expects the element types to support ==!");
    NOSTD_ASSERT(data != nullptr || size == 0);
    NOSTD_ASSERT(needle != nullptr || needle_size == 0);
    NOSTD_ASSERT(start <= size, "Start index (%) must be less than or equal to size (%)!", start, size);
    if (start > size) [[unlikely]] {
        return {};
    }
    if (needle_size == 0) [[unlikely]] {
        return {.index = start, .found = true};
    }
    if (needle_size > size - start || data == nullptr || needle == nullptr) [[unlikely]] {
        return {};
    }

    const usize last = size - needle_size;
    for (usize index = start; index <= last; index += 1) {
        if (detail::matches_at(data, index, needle, needle_size)) {
            return {.index = index, .found = true};
        }
    }
    return {};
}

template <typename T, typename U>
[[nodiscard]] constexpr Find_Index find_index(
        const T *data,
        usize size,
        const U &needle,
        usize start = 0) noexcept {
    static_assert(Is_Equal_Comparable<T, U>, "find_index() expects the element type to support ==!");
    NOSTD_ASSERT(data != nullptr || size == 0);
    NOSTD_ASSERT(start <= size, "Start index (%) must be less than or equal to size (%)!", start, size);
    if (start > size) [[unlikely]] {
        return {};
    }

    for (usize index = start; index < size; index += 1) {
        if (Default_Equal{}(data[index], needle)) return {.index = index, .found = true};
    }
    return {};
}

template <typename T, typename U>
[[nodiscard]] constexpr Find_Index find_index_from_right(
        const T *data,
        usize size,
        const U *needle,
        usize needle_size) noexcept {
    static_assert(Is_Equal_Comparable<T, U>, "find_index_from_right() expects the element types to support ==!");
    NOSTD_ASSERT(data != nullptr || size == 0);
    NOSTD_ASSERT(needle != nullptr || needle_size == 0);
    if (needle_size == 0 || needle_size > size || data == nullptr || needle == nullptr) [[unlikely]] {
        return {};
    }

    usize index = size - needle_size;
    while (true) {
        if (detail::matches_at(data, index, needle, needle_size)) return {.index = index, .found = true};
        if (index == 0) break;
        index -= 1;
    }
    return {};
}

template <typename T, typename U>
[[nodiscard]] constexpr Find_Index find_index_from_right(
        const T *data,
        usize size,
        const U &needle) noexcept {
    static_assert(Is_Equal_Comparable<T, U>, "find_index_from_right() expects the element type to support ==!");
    NOSTD_ASSERT(data != nullptr || size == 0);

    usize index = size;
    while (index > 0) {
        index -= 1;
        if (Default_Equal{}(data[index], needle)) return {.index = index, .found = true};
    }
    return {};
}

template <typename T, typename U>
[[nodiscard]] constexpr s32 compare(const T *left, const U *right, usize count) noexcept {
    static_assert(
            Is_Less_Comparable<T, U> && Is_Less_Comparable<U, T>,
            "compare() expects the element types to support <!");
    NOSTD_ASSERT(left != nullptr || count == 0);
    NOSTD_ASSERT(right != nullptr || count == 0);

    for (usize index = 0; index < count; index += 1) {
        if (left[index] < right[index]) return -1;
        if (right[index] < left[index]) return 1;
    }
    return 0;
}

template <typename T, typename U>
[[nodiscard]] constexpr s32 compare(
        const T *left,
        usize left_size,
        const U *right,
        usize right_size) noexcept {
    static_assert(
            Is_Less_Comparable<T, U> && Is_Less_Comparable<U, T>,
            "compare() expects the element types to support <!");
    NOSTD_ASSERT(left != nullptr || left_size == 0);
    NOSTD_ASSERT(right != nullptr || right_size == 0);

    const usize shared = left_size < right_size ? left_size : right_size;
    const s32 order    = compare(left, right, shared);
    if (order != 0) return order;
    if (left_size < right_size) return -1;
    if (left_size > right_size) return 1;
    return 0;
}

template <typename T, typename U>
[[nodiscard]] constexpr usize count(const T *data, usize size, const U &value) noexcept {
    static_assert(Is_Equal_Comparable<T, U>, "count() expects the element type to support ==!");
    NOSTD_ASSERT(data != nullptr || size == 0);

    usize found = 0;
    for (usize index = 0; index < size; index += 1) {
        if (Default_Equal{}(data[index], value)) found += 1;
    }
    return found;
}

template <typename T, typename U>
[[nodiscard]] constexpr bool ranges_equal(const T *left, const U *right, usize count) noexcept {
    static_assert(Is_Equal_Comparable<T, U>, "ranges_equal() expects the element types to support ==!");
    NOSTD_ASSERT(left != nullptr || count == 0);
    NOSTD_ASSERT(right != nullptr || count == 0);

    for (usize index = 0; index < count; index += 1) {
        if (!Default_Equal{}(left[index], right[index])) return false;
    }
    return true;
}

template <typename T, typename U>
[[nodiscard]] constexpr bool ranges_equal(
        const T *left,
        usize left_size,
        const U *right,
        usize right_size) noexcept {
    static_assert(Is_Equal_Comparable<T, U>, "ranges_equal() expects the element types to support ==!");
    NOSTD_ASSERT(left != nullptr || left_size == 0);
    NOSTD_ASSERT(right != nullptr || right_size == 0);

    if (left_size != right_size) return false;
    return ranges_equal(left, right, left_size);
}

template <typename T, typename U>
[[nodiscard]] constexpr bool contains(const T *data, usize size, const U &needle) noexcept {
    return find_index(data, size, needle).found;
}

template <typename T, typename U>
[[nodiscard]] constexpr bool contains(
        const T *data,
        usize size,
        const U *needle,
        usize needle_size) noexcept {
    return find_index(data, size, needle, needle_size, 0).found;
}

} // namespace nostd
