#pragma once

#include <nostd/algorithm.hpp>
#include <nostd/math.hpp>
#include <nostd/assert.hpp>
#include <nostd/bit.hpp>
#include <nostd/mem/allocator.hpp>
#include <nostd/mem/common.hpp>
#include <nostd/meta.hpp>
#include <nostd/panic.hpp>
#include <nostd/types.hpp>

namespace nostd {

// Runs at or below this length are finished with insertion sort.
inline constexpr usize INSERTION_SORT_THRESHOLD = 16;

// Below this length, radix sort loses to introsort.
inline constexpr usize RADIX_SORT_THRESHOLD = 256;

// Natural runs shorter than the computed minimum are extended to this range.
// The minimum itself lands in [TIM_SORT_MIN_MERGE, TIM_SORT_MIN_MERGE * 2).
inline constexpr usize TIM_SORT_MIN_MERGE = 32;

// Enough pending runs for any 64-bit length under the merge invariant below.
inline constexpr usize TIM_SORT_MAX_RUNS = 85;

// `less(left, right)` is true when left belongs strictly before right.
template <typename Less, typename T>
concept Is_Less_Function = requires(const Less &less, const T &left, const T &right) {
    static_cast<bool>(less(left, right));
};

// Radix sort orders the bits, so the type has to be a fixed-width scalar.
// Enums are included for an explicit radix_sort. sort() leaves them to introsort,
// because a user-defined operator< may disagree with the underlying value.
template <typename T>
concept Is_Radix_Sortable =
        Is_Integer<T> || Is_Floating<T> || Is_Bool<T> || Is_Character<T> || Is_Enum<T>;

template <Is_Trivial_Value T, typename Less>
    requires Is_Less_Function<Less, T>
constexpr void insertion_sort(T *data, usize size, const Less &less) noexcept;

template <Is_Trivial_Value T, typename Less>
    requires Is_Less_Function<Less, T>
constexpr void heap_sort(T *data, usize size, const Less &less) noexcept;

namespace detail {

struct Sort_Less_Than {
    template <typename T>
    [[nodiscard]] constexpr bool operator()(const T &left, const T &right) const noexcept {
        return left < right;
    }
};

// Unsigned key in the same width. Signed values flip the sign bit so unsigned
// order matches numeric order. Floats use the float-flip total order:
// -NaN, -infinity, negatives, -0, +0, positives, +infinity, NaN.
// Overloads stay concrete. One deduced function here crashes MSVC.
[[nodiscard]] constexpr u8 to_radix_key(bool value) noexcept {
    return static_cast<u8>(value);
}

[[nodiscard]] constexpr u8 to_radix_key(u8 value) noexcept {
    return value;
}

[[nodiscard]] constexpr u8 to_radix_key(s8 value) noexcept {
    return static_cast<u8>(static_cast<u8>(value) ^ 0x80u);
}

[[nodiscard]] constexpr u8 to_radix_key(char value) noexcept {
    if constexpr (static_cast<char>(-1) < char{}) return static_cast<u8>(static_cast<u8>(value) ^ 0x80u);
    else return static_cast<u8>(value);
}

[[nodiscard]] constexpr u8 to_radix_key(char8 value) noexcept {
    return static_cast<u8>(value);
}

[[nodiscard]] constexpr u16 to_radix_key(u16 value) noexcept {
    return value;
}

[[nodiscard]] constexpr u16 to_radix_key(s16 value) noexcept {
    return static_cast<u16>(static_cast<u16>(value) ^ 0x8000u);
}

[[nodiscard]] constexpr u16 to_radix_key(char16 value) noexcept {
    return static_cast<u16>(value);
}

[[nodiscard]] constexpr u32 to_radix_key(u32 value) noexcept {
    return value;
}

[[nodiscard]] constexpr u32 to_radix_key(s32 value) noexcept {
    return static_cast<u32>(value) ^ 0x80000000u;
}

[[nodiscard]] constexpr u32 to_radix_key(char32 value) noexcept {
    return static_cast<u32>(value);
}

[[nodiscard]] constexpr u64 to_radix_key(u64 value) noexcept {
    return value;
}

[[nodiscard]] constexpr u64 to_radix_key(s64 value) noexcept {
    return static_cast<u64>(value) ^ 0x8000000000000000ull;
}

template <typename T>
    requires (Is_Same<Remove_CV_Type<T>, long> && sizeof(long) == 4)
[[nodiscard]] constexpr u32 to_radix_key(T value) noexcept {
    return static_cast<u32>(static_cast<u32>(value) ^ 0x80000000u);
}

template <typename T>
    requires (Is_Same<Remove_CV_Type<T>, long> && sizeof(long) == 8)
[[nodiscard]] constexpr u64 to_radix_key(T value) noexcept {
    return static_cast<u64>(value) ^ 0x8000000000000000ull;
}

template <typename T>
    requires (Is_Same<Remove_CV_Type<T>, unsigned long> && sizeof(unsigned long) == 4)
[[nodiscard]] constexpr u32 to_radix_key(T value) noexcept {
    return static_cast<u32>(value);
}

template <typename T>
    requires (Is_Same<Remove_CV_Type<T>, unsigned long> && sizeof(unsigned long) == 8)
[[nodiscard]] constexpr u64 to_radix_key(T value) noexcept {
    return static_cast<u64>(value);
}

template <typename T>
    requires (Is_Same<Remove_CV_Type<T>, wchar> && sizeof(wchar) == 2)
[[nodiscard]] constexpr u16 to_radix_key(T value) noexcept {
    const u16 bits = static_cast<u16>(value);
    if constexpr (static_cast<wchar>(-1) < wchar{}) return static_cast<u16>(bits ^ 0x8000u);
    else return bits;
}

template <typename T>
    requires (Is_Same<Remove_CV_Type<T>, wchar> && sizeof(wchar) == 4)
[[nodiscard]] constexpr u32 to_radix_key(T value) noexcept {
    const u32 bits = static_cast<u32>(value);
    if constexpr (static_cast<wchar>(-1) < wchar{}) return bits ^ 0x80000000u;
    else return bits;
}

[[nodiscard]] constexpr u32 to_radix_key(const f32 &value) noexcept {
    const u32 bits = bit_cast<u32>(value);
    const u32 mask = (bits & 0x80000000u) == 0 ? 0x80000000u : 0xFFFFFFFFu;
    return bits ^ mask;
}

[[nodiscard]] constexpr u64 to_radix_key(const f64 &value) noexcept {
    const u64 bits = bit_cast<u64>(value);
    const u64 sign = 0x8000000000000000ull;
    const u64 mask = (bits & sign) == 0 ? sign : ~u64{0};
    return bits ^ mask;
}

template <Is_Enum T>
[[nodiscard]] constexpr auto to_radix_key(T value) noexcept {
    using Underlying = __underlying_type(T);
    return to_radix_key(static_cast<Underlying>(value));
}

// Inverse of to_radix_key for a one-byte value. counting_sort rebuilds from keys.
template <typename T>
[[nodiscard]] constexpr T from_radix_byte(u8 key) noexcept {
    if constexpr (Is_Bool<T>) {
        return key != 0;
    } else if constexpr (Is_Enum<T>) {
        using Underlying = __underlying_type(T);
        return static_cast<T>(from_radix_byte<Underlying>(key));
    } else if constexpr (Is_Same<T, s8> || (Is_Same<T, char> && static_cast<char>(-1) < char{})) {
        return bit_cast<T>(static_cast<u8>(key ^ 0x80u));
    } else {
        static_assert(sizeof(T) == 1, "counting_sort() expects a one-byte value!");
        return bit_cast<T>(key);
    }
}

template <typename Key>
[[nodiscard]] constexpr u8 radix_byte(Key key, u32 shift) noexcept {
    return static_cast<u8>(key >> shift);
}

// Index of the median of the three positions.
template <typename T, typename Less>
[[nodiscard]] constexpr usize median_index(
        const T *data,
        usize first,
        usize second,
        usize third,
        const Less &less) noexcept {
    if (less(data[second], data[first])) {
        if (less(data[third], data[second])) return second;
        if (less(data[third], data[first])) return third;
        return first;
    }
    if (less(data[third], data[second])) {
        if (less(data[third], data[first])) return first;
        return third;
    }
    return second;
}

// Leaves the pivot in data[begin]. Large introsort ranges use Tukey's ninther.
template <typename T, typename Less>
constexpr void move_pivot_to_front(T *data, usize begin, usize end, bool ninther, const Less &less) noexcept {
    const usize length = end - begin;
    const usize last   = end - 1;
    usize chosen       = begin;
    if (ninther && length >= 128) {
        const usize step   = length / 8;
        const usize mid    = begin + length / 2;
        const usize left   = median_index(data, begin, begin + step, begin + step * 2, less);
        const usize center = median_index(data, mid - step, mid, mid + step, less);
        const usize right  = median_index(data, last - step * 2, last - step, last, less);
        chosen             = median_index(data, left, center, right, less);
    } else {
        chosen = median_index(data, begin, begin + length / 2, last, less);
    }
    if (chosen != begin) swap(data + begin, data + chosen);
}

// Hoare partition. The pivot value is data[begin], and it is copied first.
// Returns the start of the right side. Both sides are non-empty and strictly smaller.
template <typename T, typename Less>
[[nodiscard]] constexpr usize partition_hoare(T *data, usize begin, usize end, const Less &less) noexcept {
    const T pivot = data[begin];
    usize i       = begin;
    usize j       = end;
    while (true) {
        do {
            NOSTD_ASSERT(j > begin);
            j -= 1;
        } while (less(pivot, data[j]));
        while (less(data[i], pivot)) {
            i += 1;
            NOSTD_ASSERT(i < end);
        }
        if (i >= j) return j + 1;
        swap(data + i, data + j);
        i += 1;
    }
}

template <typename T, typename Less>
constexpr void quick_loop(T *data, usize begin, usize end, const Less &less) noexcept {
    while (end - begin > INSERTION_SORT_THRESHOLD) {
        move_pivot_to_front(data, begin, end, false, less);
        const usize mid = partition_hoare(data, begin, end, less);
        NOSTD_ASSERT(mid > begin && mid < end);
        if (mid - begin < end - mid) {
            quick_loop(data, begin, mid, less);
            begin = mid;
        } else {
            quick_loop(data, mid, end, less);
            end = mid;
        }
    }
}

[[nodiscard]] constexpr u32 intro_depth(usize size) noexcept {
    const u32 log = sizeof(usize) * 8u - 1u - count_leading_zeros(size);
    return log * 2u;
}

template <typename T, typename Less>
constexpr void intro_loop(T *data, usize begin, usize end, u32 depth, const Less &less) noexcept {
    while (end - begin > INSERTION_SORT_THRESHOLD) {
        if (depth == 0) {
            heap_sort(data + begin, end - begin, less);
            return;
        }

        depth -= 1;
        move_pivot_to_front(data, begin, end, true, less);
        const usize mid = partition_hoare(data, begin, end, less);
        NOSTD_ASSERT(mid > begin && mid < end);
        if (mid - begin < end - mid) {
            intro_loop(data, begin, mid, depth, less);
            begin = mid;
        } else {
            intro_loop(data, mid, end, depth, less);
            end = mid;
        }
    }
}

template <typename T, typename Less>
constexpr void merge_adjacent(
        const T *source,
        usize left,
        usize right,
        T *destination,
        const Less &less) noexcept {
    usize left_index  = 0;
    usize right_index = 0;
    usize out         = 0;
    while (left_index < left && right_index < right) {
        if (less(source[left + right_index], source[left_index])) {
            destination[out] = source[left + right_index];
            right_index += 1;
        } else {
            destination[out] = source[left_index];
            left_index += 1;
        }
        out += 1;
    }
    if (left_index < left) copy(destination + out, source + left_index, left - left_index);
    if (right_index < right) copy(destination + out, source + left + right_index, right - right_index);
}

// First position where value belongs after every equal element.
template <typename T, typename Less>
[[nodiscard]] constexpr usize upper_bound(const T *data, usize count, const T &value, const Less &less) noexcept {
    usize low  = 0;
    usize high = count;
    while (low < high) {
        const usize mid = low + (high - low) / 2;
        if (less(value, data[mid])) high = mid;
        else low = mid + 1;
    }
    return low;
}

// `sorted_prefix` elements are already ordered. Later elements are inserted stably.
template <typename T, typename Less>
constexpr void binary_insert(T *data, usize size, usize sorted_prefix, const Less &less) noexcept {
    usize index = sorted_prefix == 0 ? 1 : sorted_prefix;
    for (; index < size; index += 1) {
        T value         = data[index];
        const usize pos = upper_bound(data, index, value, less);
        if (pos == index) continue;
        move(data + pos + 1, data + pos, index - pos);
        data[pos] = value;
    }
}

// Strictly descending runs are reversed, so equal neighbors stay in order.
template <typename T, typename Less>
[[nodiscard]] constexpr usize take_run(T *data, usize size, const Less &less) noexcept {
    if (size <= 1) return size;
    usize index = 2;
    if (less(data[1], data[0])) {
        while (index < size && less(data[index], data[index - 1])) {
            index += 1;
        }
        reverse(data, index);
        return index;
    }

    while (index < size && !less(data[index], data[index - 1])) {
        index += 1;
    }
    return index;
}

[[nodiscard]] constexpr usize tim_min_run(usize size) noexcept {
    usize extra = 0;
    while (size >= TIM_SORT_MIN_MERGE * 2) {
        extra |= size & 1u;
        size >>= 1;
    }
    return size + extra;
}

struct Sort_Run {
    usize base   = 0;
    usize length = 0;
};

template <typename T, typename Less>
constexpr void merge_low(
        T *destination,
        const T *left,
        usize left_size,
        const T *right,
        usize right_size,
        const Less &less) noexcept {
    usize left_index  = 0;
    usize right_index = 0;
    usize out         = 0;
    while (left_index < left_size && right_index < right_size) {
        if (less(right[right_index], left[left_index])) {
            const T value       = right[right_index];
            destination[out]    = value;
            right_index += 1;
        } else {
            destination[out] = left[left_index];
            left_index += 1;
        }
        out += 1;
    }
    if (left_index < left_size) copy(destination + out, left + left_index, left_size - left_index);
}

// Fills the destination from the back. Equal elements are taken from the right,
// which keeps the left run's equals in front.
template <typename T, typename Less>
constexpr void merge_high(
        T *destination,
        const T *left,
        usize left_size,
        const T *right,
        usize right_size,
        const Less &less) noexcept {
    usize left_index  = left_size;
    usize right_index = right_size;
    usize out         = left_size + right_size;
    while (left_index > 0 && right_index > 0) {
        out -= 1;
        if (less(right[right_index - 1], left[left_index - 1])) {
            left_index -= 1;
            const T value    = left[left_index];
            destination[out] = value;
        } else {
            right_index -= 1;
            destination[out] = right[right_index];
        }
    }
    if (right_index > 0) copy(destination, right, right_index);
}

template <typename T, typename Less>
constexpr void merge_runs(T *data, T *buffer, Sort_Run left, Sort_Run right, const Less &less) noexcept {
    NOSTD_ASSERT(left.base + left.length == right.base);

    T *left_data  = data + left.base;
    T *right_data = data + right.base;
    usize left_size  = left.length;
    usize right_size = right.length;
    if (left_size == 0 || right_size == 0) return;
    if (!less(right_data[0], left_data[left_size - 1])) return;
    if (less(right_data[right_size - 1], left_data[0])) {
        reverse(left_data, left_size);
        reverse(right_data, right_size);
        reverse(left_data, left_size + right_size);
        return;
    }

    const usize skip = upper_bound(left_data, left_size, right_data[0], less);
    left_data += skip;
    left_size -= skip;
    if (left_size == 0) return;
    right_size = upper_bound(right_data, right_size, left_data[left_size - 1], less);
    if (right_size == 0) return;

    // The smaller side fits in the half-size buffer. Trimmed runs stay adjacent.
    if (left_size <= right_size) {
        NOSTD_ASSERT(buffer != nullptr);
        copy(buffer, left_data, left_size);
        merge_low(left_data, buffer, left_size, right_data, right_size, less);
    } else {
        NOSTD_ASSERT(buffer != nullptr);
        copy(buffer, right_data, right_size);
        merge_high(left_data, left_data, left_size, buffer, right_size, less);
    }
}

constexpr void absorb_run(Sort_Run *stack, usize *count, usize index) noexcept {
    stack[index].length += stack[index + 1].length;
    for (usize slot = index + 1; slot + 1 < *count; slot += 1) {
        stack[slot] = stack[slot + 1];
    }
    *count -= 1;
}

template <typename T, typename Less>
constexpr void merge_at(
        T *data,
        T **buffer,
        Allocator allocator,
        usize capacity,
        Sort_Run *stack,
        usize *count,
        usize index,
        const Less &less) noexcept {
    const Sort_Run left  = stack[index];
    const Sort_Run right = stack[index + 1];
    // A copy is needed only when the runs interleave. A block rotate covers the case
    // where the whole right run belongs before the left, and that uses no buffer.
    const bool needs_buffer =
            left.length > 0 &&
            right.length > 0 &&
            less(data[right.base], data[left.base + left.length - 1]) &&
            !less(data[right.base + right.length - 1], data[left.base]);
    if (needs_buffer && *buffer == nullptr) {
        *buffer = any_allocate_array<T>(allocator, capacity);
        if (*buffer == nullptr) [[unlikely]] {
            NOSTD_PANIC("Sort allocation failed!");
        }
    }
    merge_runs(data, *buffer, left, right, less);
    absorb_run(stack, count, index);
}

// Pending-run invariant, including the 2015 fix that also looks two runs back:
//   run[i - 3] > run[i - 2] + run[i - 1]
//   run[i - 2] > run[i - 1]
template <typename T, typename Less>
constexpr void collapse_runs(
        T *data,
        T **buffer,
        Allocator allocator,
        usize capacity,
        Sort_Run *stack,
        usize *count,
        bool force,
        const Less &less) noexcept {
    while (*count > 1) {
        usize index = *count - 2;
        if (!force) {
            const bool unbalanced =
                    (index > 0 && stack[index - 1].length <= stack[index].length + stack[index + 1].length) ||
                    (index > 1 && stack[index - 2].length <= stack[index - 1].length + stack[index].length);
            if (!unbalanced) return;
        }
        if (index > 0 && stack[index - 1].length < stack[index + 1].length) index -= 1;
        merge_at(data, buffer, allocator, capacity, stack, count, index, less);
    }
}

template <Is_Trivial_Value T>
    requires (Is_Radix_Sortable<T> && sizeof(T) == 1)
constexpr void counting_sort_bytes(T *data, usize size) noexcept {
    usize counts[256] = {};
    for (usize index = 0; index < size; index += 1) {
        counts[to_radix_key(data[index])] += 1;
    }

    usize cursor = 0;
    for (u32 key = 0; key < 256; key += 1) {
        const usize amount = counts[key];
        if (amount == 0) continue;
        fill(data + cursor, from_radix_byte<T>(static_cast<u8>(key)), amount);
        cursor += amount;
    }
}

// False only when the scratch buffer cannot be allocated.
template <Is_Trivial_Value T>
    requires Is_Radix_Sortable<T>
[[nodiscard]] constexpr bool try_radix_sort(T *data, usize size, Allocator allocator) noexcept {
    NOSTD_ASSERT(data != nullptr || size == 0);
    if (size <= 1) [[unlikely]] {
        return true;
    }

    if constexpr (sizeof(T) == 1) {
        counting_sort_bytes(data, size);
        return true;
    } else {
        constexpr u32 passes        = static_cast<u32>(sizeof(T));
        usize histogram[8][256]     = {};
        for (usize index = 0; index < size; index += 1) {
            const auto key = to_radix_key(data[index]);
            for (u32 pass = 0; pass < passes; pass += 1) {
                histogram[pass][radix_byte(key, pass * 8u)] += 1;
            }
        }

        T *buffer = any_allocate_array<T>(allocator, size);
        if (buffer == nullptr) [[unlikely]] {
            return false;
        }

        T *source     = data;
        T *dest       = buffer;
        bool in_place = true;
        for (u32 pass = 0; pass < passes; pass += 1) {
            const auto first_key = to_radix_key(source[0]);
            if (histogram[pass][radix_byte(first_key, pass * 8u)] == size) continue;

            usize offset[256];
            offset[0] = 0;
            for (u32 byte = 1; byte < 256; byte += 1) {
                offset[byte] = offset[byte - 1] + histogram[pass][byte - 1];
            }
            for (usize index = 0; index < size; index += 1) {
                const u8 byte = radix_byte(to_radix_key(source[index]), pass * 8u);
                T *target     = dest + offset[byte];
                if constexpr (Is_Floating<T>) {
                    if consteval {
                        *target = source[index];
                    } else {
                        // Floating-point loads on x87 can quiet signaling NaNs.
                        copy_memory(target, source + index, sizeof(T));
                    }
                } else {
                    *target = source[index];
                }
                offset[byte] += 1;
            }

            T *swap  = source;
            source   = dest;
            dest     = swap;
            in_place = !in_place;
        }
        if (!in_place) copy(data, source, size);
        any_free_array(allocator, buffer);
        return true;
    }
}

} // namespace detail

// Stable. Elements move by assignment.
template <Is_Trivial_Value T, typename Less>
    requires Is_Less_Function<Less, T>
constexpr void insertion_sort(T *data, usize size, const Less &less) noexcept {
    NOSTD_ASSERT(data != nullptr || size == 0);

    for (usize index = 1; index < size; index += 1) {
        T value   = data[index];
        usize hole = index;
        while (hole > 0 && less(value, data[hole - 1])) {
            data[hole] = data[hole - 1];
            hole -= 1;
        }
        data[hole] = value;
    }
}

template <Is_Trivial_Value T>
constexpr void insertion_sort(T *data, usize size) noexcept {
    static_assert(Is_Less_Comparable<T>, "insertion_sort() expects the element type to support <!");
    insertion_sort(data, size, detail::Sort_Less_Than{});
}

template <Is_Trivial_Value T, typename Less>
    requires Is_Less_Function<Less, T>
constexpr void heap_sort(T *data, usize size, const Less &less) noexcept {
    NOSTD_ASSERT(data != nullptr || size == 0);
    if (size <= 1) [[unlikely]] {
        return;
    }

    usize start = size / 2;
    while (start > 0) {
        start -= 1;
        usize root = start;
        while (true) {
            const usize left = root * 2 + 1;
            if (left >= size) break;
            usize largest = root;
            if (less(data[largest], data[left])) largest = left;
            const usize right = left + 1;
            if (right < size && less(data[largest], data[right])) largest = right;
            if (largest == root) break;
            swap(data + root, data + largest);
            root = largest;
        }
    }

    usize end = size;
    while (end > 1) {
        end -= 1;
        swap(data, data + end);
        usize root  = 0;
        usize count = end;
        while (true) {
            const usize left = root * 2 + 1;
            if (left >= count) break;
            usize largest = root;
            if (less(data[largest], data[left])) largest = left;
            const usize right = left + 1;
            if (right < count && less(data[largest], data[right])) largest = right;
            if (largest == root) break;
            swap(data + root, data + largest);
            root = largest;
        }
    }
}

template <Is_Trivial_Value T>
constexpr void heap_sort(T *data, usize size) noexcept {
    static_assert(Is_Less_Comparable<T>, "heap_sort() expects the element type to support <!");
    heap_sort(data, size, detail::Sort_Less_Than{});
}

// Not hardened against adversarial input. intro_sort is the version that is.
template <Is_Trivial_Value T, typename Less>
    requires Is_Less_Function<Less, T>
constexpr void quick_sort(T *data, usize size, const Less &less) noexcept {
    NOSTD_ASSERT(data != nullptr || size == 0);
    if (size <= INSERTION_SORT_THRESHOLD) {
        insertion_sort(data, size, less);
        return;
    }
    detail::quick_loop(data, 0, size, less);
    insertion_sort(data, size, less);
}

template <Is_Trivial_Value T>
constexpr void quick_sort(T *data, usize size) noexcept {
    static_assert(Is_Less_Comparable<T>, "quick_sort() expects the element type to support <!");
    quick_sort(data, size, detail::Sort_Less_Than{});
}

// Stable. One scratch buffer of `size` elements. Small inputs do not allocate.
template <Is_Trivial_Value T, typename Less>
    requires Is_Less_Function<Less, T>
constexpr void merge_sort(T *data, usize size, const Less &less, Allocator allocator = get_allocator()) noexcept {
    NOSTD_ASSERT(data != nullptr || size == 0);

    usize offset = 0;
    while (offset < size) {
        const usize count = min(INSERTION_SORT_THRESHOLD, size - offset);
        insertion_sort(data + offset, count, less);
        offset += count;
    }
    if (size <= INSERTION_SORT_THRESHOLD) return;

    T *buffer = any_allocate_array<T>(allocator, size);
    if (buffer == nullptr) [[unlikely]] {
        NOSTD_PANIC("Sort allocation failed!");
    }

    T *source      = data;
    T *destination = buffer;
    bool in_place  = true;
    usize width    = INSERTION_SORT_THRESHOLD;
    while (true) {
        const usize step = width * 2;
        for (usize start = 0; start < size; start += step) {
            const usize left  = min(width, size - start);
            const usize right = left < size - start ? min(width, size - start - left) : 0;
            detail::merge_adjacent(source + start, left, right, destination + start, less);
        }
        T *swap    = source;
        source     = destination;
        destination = swap;
        in_place   = !in_place;
        if (width >= size - width) break;
        width *= 2;
    }
    if (!in_place) copy(data, source, size);
    any_free_array(allocator, buffer);
}

template <Is_Trivial_Value T>
constexpr void merge_sort(T *data, usize size, Allocator allocator = get_allocator()) noexcept {
    static_assert(Is_Less_Comparable<T>, "merge_sort() expects the element type to support <!");
    merge_sort(data, size, detail::Sort_Less_Than{}, allocator);
}

// In place. One-byte integers, characters, bools, and enums only.
template <Is_Trivial_Value T>
constexpr void counting_sort(T *data, usize size) noexcept {
    static_assert(
            Is_Radix_Sortable<T> && sizeof(T) == 1,
            "counting_sort() expects a one-byte integer, character, bool, or enum!");
    NOSTD_ASSERT(data != nullptr || size == 0);
    if (size <= 1) [[unlikely]] {
        return;
    }
    detail::counting_sort_bytes(data, size);
}

// Stable. One-byte values are counting-sorted and do not allocate.
// Wider values need a scratch buffer of `size` elements.
// Floats are ordered totally: -NaN, -infinity, -0, +0, +infinity, NaN.
template <Is_Trivial_Value T>
constexpr void radix_sort(T *data, usize size, Allocator allocator = get_allocator()) noexcept {
    static_assert(Is_Radix_Sortable<T>, "radix_sort() expects an integer, character, bool, enum, or floating type!");
    if (!detail::try_radix_sort(data, size, allocator)) [[unlikely]] {
        NOSTD_PANIC("Sort allocation failed!");
    }
}

// Quicksort, then heapsort once the recursion budget is spent, then insertion sort.
template <Is_Trivial_Value T, typename Less>
    requires Is_Less_Function<Less, T>
constexpr void intro_sort(T *data, usize size, const Less &less) noexcept {
    NOSTD_ASSERT(data != nullptr || size == 0);

    if (size <= INSERTION_SORT_THRESHOLD) {
        insertion_sort(data, size, less);
        return;
    }
    detail::intro_loop(data, 0, size, detail::intro_depth(size), less);
    insertion_sort(data, size, less);
}

template <Is_Trivial_Value T>
constexpr void intro_sort(T *data, usize size) noexcept {
    static_assert(Is_Less_Comparable<T>, "intro_sort() expects the element type to support <!");
    intro_sort(data, size, detail::Sort_Less_Than{});
}

// Stable. Natural runs, binary insertion for short ones, then merging.
// The scratch buffer is half the input and is allocated only when two runs interleave.
template <Is_Trivial_Value T, typename Less>
    requires Is_Less_Function<Less, T>
constexpr void tim_sort(T *data, usize size, const Less &less, Allocator allocator = get_allocator()) noexcept {
    NOSTD_ASSERT(data != nullptr || size == 0);
    if (size <= 1) [[unlikely]] {
        return;
    }

    const usize min_run = detail::tim_min_run(size);
    if (size <= min_run) {
        detail::binary_insert(data, size, 1, less);
        return;
    }

    detail::Sort_Run stack[TIM_SORT_MAX_RUNS] = {};
    usize run_count         = 0;
    T *buffer               = nullptr;
    const usize buffer_size = size / 2;

    usize start = 0;
    while (start < size) {
        usize run = detail::take_run(data + start, size - start, less);
        if (run < min_run) {
            const usize forced = min(min_run, size - start);
            detail::binary_insert(data + start, forced, run, less);
            run = forced;
        }
        if (run_count >= TIM_SORT_MAX_RUNS) [[unlikely]] {
            if (buffer != nullptr) any_free_array(allocator, buffer);
            NOSTD_ASSERT(false, "Sort run stack is full (runs: %)!", run_count);
            NOSTD_PANIC("Sort run stack is full!");
        }
        stack[run_count] = {.base = start, .length = run};
        run_count += 1;
        detail::collapse_runs(data, &buffer, allocator, buffer_size, stack, &run_count, false, less);
        start += run;
    }
    detail::collapse_runs(data, &buffer, allocator, buffer_size, stack, &run_count, true, less);
    if (buffer != nullptr) any_free_array(allocator, buffer);
}

template <Is_Trivial_Value T>
constexpr void tim_sort(T *data, usize size, Allocator allocator = get_allocator()) noexcept {
    static_assert(Is_Less_Comparable<T>, "tim_sort() expects the element type to support <!");
    tim_sort(data, size, detail::Sort_Less_Than{}, allocator);
}

// Unstable. Small ranges use insertion sort. At compile time the rest uses introsort,
// so this is a constant expression on every supported compiler.
// At run time, large integers, characters, bools, and floats use radix sort when the
// scratch buffer can be allocated, and introsort when it cannot. Enums and a custom
// comparator always use introsort.
template <Is_Trivial_Value T, typename Less>
    requires Is_Less_Function<Less, T>
constexpr void sort(T *data, usize size, const Less &less, Allocator = get_allocator()) noexcept {
    NOSTD_ASSERT(data != nullptr || size == 0);

    if (size <= INSERTION_SORT_THRESHOLD) {
        insertion_sort(data, size, less);
        return;
    }
    intro_sort(data, size, less);
}

template <Is_Trivial_Value T>
constexpr void sort(T *data, usize size, Allocator allocator = get_allocator()) noexcept {
    static_assert(Is_Less_Comparable<T>, "sort() expects the element type to support <!");
    NOSTD_ASSERT(data != nullptr || size == 0);

    if (size <= INSERTION_SORT_THRESHOLD) {
        insertion_sort(data, size);
        return;
    }
    if consteval {
        intro_sort(data, size);
        return;
    }
    if constexpr (Is_Enum<T> || !Is_Radix_Sortable<T>) {
        intro_sort(data, size);
    } else if constexpr (sizeof(T) == 1) {
        counting_sort(data, size);
    } else if (size >= RADIX_SORT_THRESHOLD && detail::try_radix_sort(data, size, allocator)) {
        return;
    } else {
        intro_sort(data, size);
    }
}

// Stable. Integers, characters, bools, and enums have no observable tie order, so they
// use sort(). Floats use tim_sort so -0 and +0 keep their original order. A custom
// comparator always uses tim_sort.
template <Is_Trivial_Value T, typename Less>
    requires Is_Less_Function<Less, T>
constexpr void stable_sort(T *data, usize size, const Less &less, Allocator allocator = get_allocator()) noexcept {
    tim_sort(data, size, less, allocator);
}

template <Is_Trivial_Value T>
constexpr void stable_sort(T *data, usize size, Allocator allocator = get_allocator()) noexcept {
    static_assert(Is_Less_Comparable<T>, "stable_sort() expects the element type to support <!");

    if constexpr (Is_Floating<T>) {
        tim_sort(data, size, allocator);
    } else if constexpr (Is_Integer<T> || Is_Character<T> || Is_Bool<T> || Is_Enum<T>) {
        sort(data, size, allocator);
    } else {
        tim_sort(data, size, allocator);
    }
}

template <typename T, typename Less>
    requires Is_Less_Function<Less, T>
[[nodiscard]] constexpr bool is_sorted(const T *data, usize size, const Less &less) noexcept {
    NOSTD_ASSERT(data != nullptr || size == 0);

    for (usize index = 1; index < size; index += 1) {
        if (less(data[index], data[index - 1])) return false;
    }
    return true;
}

template <typename T>
[[nodiscard]] constexpr bool is_sorted(const T *data, usize size) noexcept {
    static_assert(Is_Less_Comparable<T>, "is_sorted() expects the element type to support <!");
    return is_sorted(data, size, detail::Sort_Less_Than{});
}

} // namespace nostd
