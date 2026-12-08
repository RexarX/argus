#pragma once

#include <nostd/algorithm.hpp>
#include <nostd/assert.hpp>
#include <nostd/chars.hpp>
#include <nostd/detail/string_view_type.hpp>
#include <nostd/format.hpp>
#include <nostd/hash.hpp>
#include <nostd/meta.hpp>
#include <nostd/panic.hpp>
#include <nostd/slice.hpp>
#include <nostd/sort.hpp>
#include <nostd/types.hpp>
#include <nostd/unicode.hpp>

namespace nostd {

template <typename T>
struct Basic_String_Split {
    bool found = false;
    Basic_String_View<T> left;
    Basic_String_View<T> right;
};

namespace detail {

template <typename T>
[[nodiscard]] constexpr s32 compare_units(T left, T right) noexcept {
    if constexpr (sizeof(T) == 1) {
        const u8 lhs = static_cast<u8>(left);
        const u8 rhs = static_cast<u8>(right);
        if (lhs < rhs) return -1;
        if (lhs > rhs) return 1;
        return 0;
    } else {
        if (left < right) return -1;
        if (right < left) return 1;
        return 0;
    }
}

template <typename T>
[[nodiscard]] constexpr bool contains_code_unit(Basic_String_View<T> chars, T value) noexcept {
    return contains(chars.data, chars.size, value);
}

template <typename T>
[[nodiscard]] constexpr auto unmatched_left(
        Basic_String_View<T> view) noexcept -> Basic_String_Split<T> {
    Basic_String_Split<T> result{};
    result.left = view;
    return result;
}

template <typename T>
[[nodiscard]] constexpr auto unmatched_right(
        Basic_String_View<T> view) noexcept -> Basic_String_Split<T> {
    Basic_String_Split<T> result{};
    result.right = view;
    return result;
}

} // namespace detail

template <typename T>
constexpr void advance(Basic_String_View<T> *view, usize amount = 1) noexcept {
    NOSTD_ASSERT(view != nullptr);
    NOSTD_ASSERT(view->data != nullptr || view->size == 0);
    NOSTD_ASSERT(amount <= view->size, "Amount (%) exceeded string view size (%)!", amount, view->size);
    if (amount == 0) [[unlikely]] {
        return;
    }

    view->data += amount;
    view->size -= amount;
}

template <typename T>
constexpr void retract(Basic_String_View<T> *view, usize amount = 1) noexcept {
    NOSTD_ASSERT(view != nullptr);
    NOSTD_ASSERT(view->data != nullptr || view->size == 0);
    NOSTD_ASSERT(amount <= view->size, "Amount (%) exceeded string view size (%)!", amount, view->size);
    if (amount == 0) [[unlikely]] {
        return;
    }

    view->size -= amount;
}

template <typename T>
[[nodiscard]] constexpr auto slice(
        Basic_String_View<T> view,
        usize offset) noexcept -> Basic_String_View<T> {
    NOSTD_ASSERT(view.data != nullptr || view.size == 0);
    NOSTD_ASSERT(offset <= view.size, "Slice offset (%) exceeded string view size (%)!", offset, view.size);

    Basic_String_View<T> result{};
    result.size = view.size - offset;
    if (view.data != nullptr) result.data = view.data + offset;
    return result;
}

template <typename T>
[[nodiscard]] constexpr auto slice(Basic_String_View<T> view, usize offset, usize count) noexcept -> Basic_String_View<T> {
    NOSTD_ASSERT(view.data != nullptr || view.size == 0);
    NOSTD_ASSERT(offset <= view.size, "Slice offset (%) exceeded string view size (%)!", offset, view.size);
    NOSTD_ASSERT(count <= view.size - offset, "Slice count (%) exceeded remaining string view size (%)!", count, view.size - offset);

    Basic_String_View<T> result{};
    result.size = count;
    if (view.data != nullptr) result.data = view.data + offset;
    return result;
}

template <typename T>
[[nodiscard]] constexpr Find_Index find_index(
        Basic_String_View<T> view,
        T needle,
        usize start = 0) noexcept {
    return find_index(view.data, view.size, needle, start);
}

template <typename T>
[[nodiscard]] constexpr Find_Index find_index(
        Basic_String_View<T> view,
        Identity<Basic_String_View<T>> needle,
        usize start = 0) noexcept {
    return find_index(view.data, view.size, needle.data, needle.size, start);
}

template <typename T>
[[nodiscard]] constexpr Find_Index find_index_from_right(
        Basic_String_View<T> view,
        T needle) noexcept {
    return find_index_from_right(view.data, view.size, needle);
}

template <typename T>
[[nodiscard]] constexpr Find_Index find_index_from_right(
        Basic_String_View<T> view,
        Identity<Basic_String_View<T>> needle) noexcept {
    return find_index_from_right(view.data, view.size, needle.data, needle.size);
}

template <typename T>
[[nodiscard]] constexpr Find_Index find_index_of_any(
        Basic_String_View<T> view,
        Identity<Basic_String_View<T>> chars) noexcept {
    NOSTD_ASSERT(view.data != nullptr || view.size == 0);
    NOSTD_ASSERT(chars.data != nullptr || chars.size == 0);
    if (chars.size == 0) [[unlikely]] {
        return {};
    }

    for (usize index = 0; index < view.size; index += 1) {
        if (detail::contains_code_unit(chars, view.data[index])) return {.index = index, .found = true};
    }
    return {};
}

template <typename T>
[[nodiscard]] constexpr Find_Index find_index_of_any_from_right(
        Basic_String_View<T> view,
        Identity<Basic_String_View<T>> chars) noexcept {
    NOSTD_ASSERT(view.data != nullptr || view.size == 0);
    NOSTD_ASSERT(chars.data != nullptr || chars.size == 0);
    if (chars.size == 0) [[unlikely]] {
        return {};
    }

    usize index = view.size;
    while (index > 0) {
        index -= 1;
        if (detail::contains_code_unit(chars, view.data[index])) return {.index = index, .found = true};
    }
    return {};
}

namespace detail {

template <typename T>
[[nodiscard]] constexpr auto matched_split(
        Basic_String_View<T> view,
        usize index,
        usize separator_size) noexcept -> Basic_String_Split<T> {
    Basic_String_Split<T> result{};
    result.found = true;
    result.left  = slice(view, 0, index);
    result.right = slice(view, index + separator_size);
    return result;
}

} // namespace detail

template <typename T>
[[nodiscard]] constexpr auto split_from_left(
        Basic_String_View<T> view,
        T separator) noexcept -> Basic_String_Split<T> {
    const Find_Index match = find_index(view, separator);
    if (!match.found) return detail::unmatched_left(view);
    return detail::matched_split(view, match.index, 1);
}

template <typename T>
[[nodiscard]] constexpr auto split_from_left(
        Basic_String_View<T> view,
        Identity<Basic_String_View<T>> separator) noexcept -> Basic_String_Split<T> {
    NOSTD_ASSERT(separator.size > 0);
    const Find_Index match = find_index(view, separator);
    if (!match.found) return detail::unmatched_left(view);
    return detail::matched_split(view, match.index, separator.size);
}

template <typename T>
[[nodiscard]] constexpr auto split_from_right(
        Basic_String_View<T> view,
        T separator) noexcept -> Basic_String_Split<T> {
    const Find_Index match = find_index_from_right(view, separator);
    if (!match.found) return detail::unmatched_right(view);
    return detail::matched_split(view, match.index, 1);
}

template <typename T>
[[nodiscard]] constexpr auto split_from_right(
        Basic_String_View<T> view,
        Identity<Basic_String_View<T>> separator) noexcept -> Basic_String_Split<T> {
    NOSTD_ASSERT(separator.size > 0);
    const Find_Index match = find_index_from_right(view, separator);
    if (!match.found) return detail::unmatched_right(view);
    return detail::matched_split(view, match.index, separator.size);
}

template <typename T>
[[nodiscard]] constexpr auto split_from_left_by_any(
        Basic_String_View<T> view,
        Identity<Basic_String_View<T>> chars) noexcept -> Basic_String_Split<T> {
    const Find_Index match = find_index_of_any(view, chars);
    if (!match.found) return detail::unmatched_left(view);
    return detail::matched_split(view, match.index, 1);
}

template <typename T>
[[nodiscard]] constexpr auto split_from_right_by_any(
        Basic_String_View<T> view,
        Identity<Basic_String_View<T>> chars) noexcept -> Basic_String_Split<T> {
    const Find_Index match = find_index_of_any_from_right(view, chars);
    if (!match.found) return detail::unmatched_right(view);
    return detail::matched_split(view, match.index, 1);
}

template <typename T>
[[nodiscard]] constexpr s32 compare(Basic_String_View<T> left, Identity<Basic_String_View<T>> right) noexcept {
    NOSTD_ASSERT(left.data != nullptr || left.size == 0);
    NOSTD_ASSERT(right.data != nullptr || right.size == 0);

    // A byte-sized code unit compares as unsigned. Signed char would order
    // bytes above 0x7F before ASCII, which is not memcmp order.
    if constexpr (sizeof(T) == 1) {
        const usize count = left.size < right.size ? left.size : right.size;
        for (usize index = 0; index < count; index += 1) {
            const s32 order = detail::compare_units(left.data[index], right.data[index]);
            if (order != 0) return order;
        }
        if (left.size < right.size) return -1;
        if (left.size > right.size) return 1;
        return 0;
    } else {
        return compare(left.data, left.size, right.data, right.size);
    }
}

template <Is_Character T>
[[nodiscard]] constexpr s32 compare_nocase(Basic_String_View<T> left, Identity<Basic_String_View<T>> right) noexcept {
    NOSTD_ASSERT(left.data != nullptr || left.size == 0);
    NOSTD_ASSERT(right.data != nullptr || right.size == 0);

    usize left_index  = 0;
    usize right_index = 0;
    while (left_index < left.size && right_index < right.size) {
        const Decoded left_unit  = next_code_point(create_slice(left.data + left_index, left.size - left_index));
        const Decoded right_unit = next_code_point(create_slice(right.data + right_index, right.size - right_index));
        if (left_unit.size == 0 || right_unit.size == 0) return 0;
        const u32 left_folded  = to_lower(left_unit.code_point);
        const u32 right_folded = to_lower(right_unit.code_point);
        if (left_folded < right_folded) return -1;
        if (left_folded > right_folded) return 1;
        left_index += left_unit.size;
        right_index += right_unit.size;
    }
    if (left_index < left.size) return 1;
    if (right_index < right.size) return -1;
    return 0;
}

template <typename T>
[[nodiscard]] constexpr auto trim_left(Basic_String_View<T> view) noexcept -> Basic_String_View<T> {
    NOSTD_ASSERT(view.data != nullptr || view.size == 0);

    usize index = 0;
    while (index < view.size && is_space(view.data[index])) {
        index += 1;
    }
    return slice(view, index);
}

template <typename T>
[[nodiscard]] constexpr auto trim_left(
        Basic_String_View<T> view,
        Identity<Basic_String_View<T>> chars) noexcept -> Basic_String_View<T> {
    NOSTD_ASSERT(view.data != nullptr || view.size == 0);
    NOSTD_ASSERT(chars.data != nullptr || chars.size == 0);

    usize index = 0;
    while (index < view.size && detail::contains_code_unit(chars, view.data[index])) {
        index += 1;
    }
    return slice(view, index);
}

template <typename T>
[[nodiscard]] constexpr auto trim_right(Basic_String_View<T> view) noexcept -> Basic_String_View<T> {
    NOSTD_ASSERT(view.data != nullptr || view.size == 0);

    usize count = view.size;
    while (count > 0 && is_space(view.data[count - 1])) {
        count -= 1;
    }
    return slice(view, 0, count);
}

template <typename T>
[[nodiscard]] constexpr auto trim_right(
        Basic_String_View<T> view,
        Identity<Basic_String_View<T>> chars) noexcept -> Basic_String_View<T> {
    NOSTD_ASSERT(view.data != nullptr || view.size == 0);
    NOSTD_ASSERT(chars.data != nullptr || chars.size == 0);

    usize count = view.size;
    while (count > 0 && detail::contains_code_unit(chars, view.data[count - 1])) {
        count -= 1;
    }
    return slice(view, 0, count);
}

template <typename T>
[[nodiscard]] constexpr auto trim(Basic_String_View<T> view) noexcept -> Basic_String_View<T> {
    return trim_right(trim_left(view));
}

template <typename T>
[[nodiscard]] constexpr auto trim(
        Basic_String_View<T> view,
        Identity<Basic_String_View<T>> chars) noexcept -> Basic_String_View<T> {
    return trim_right(trim_left(view, chars), chars);
}

template <typename T>
[[nodiscard]] constexpr auto stop_at_any(
        Basic_String_View<T> view,
        Identity<Basic_String_View<T>> chars) noexcept -> Basic_String_View<T> {
    const Find_Index match = find_index_of_any(view, chars);
    if (!match.found) return view;
    return slice(view, 0, match.index);
}

template <typename T>
[[nodiscard]] constexpr bool operator==(Basic_String_View<T> left, Identity<Basic_String_View<T>> right) noexcept {
    return ranges_equal(left.data, left.size, right.data, right.size);
}

template <typename T>
[[nodiscard]] constexpr bool operator!=(Basic_String_View<T> left, Identity<Basic_String_View<T>> right) noexcept {
    return !(left == right);
}

template <typename T>
[[nodiscard]] constexpr bool operator==(Basic_String_View<T> left, const T* cstr) noexcept {
    const Basic_String_View<T> right = cstr;
    return left == right;
}

template <typename T>
[[nodiscard]] constexpr bool operator!=(Basic_String_View<T> left, const T* cstr) noexcept {
    return !(left == cstr);
}

template <typename T>
[[nodiscard]] constexpr bool operator==(const T* cstr, Basic_String_View<T> right) noexcept {
    const Basic_String_View<T> left = cstr;
    return right == left;
}

template <typename T>
[[nodiscard]] constexpr bool operator!=(const T* cstr, Basic_String_View<T> right) noexcept {
    return !(cstr == right);
}

template <typename T>
[[nodiscard]] constexpr bool begins_with(Basic_String_View<T> view, Identity<Basic_String_View<T>> prefix) noexcept {
    NOSTD_ASSERT(view.data != nullptr || view.size == 0);
    NOSTD_ASSERT(prefix.data != nullptr || prefix.size == 0);

    if (prefix.size > view.size) return false;
    for (usize index = 0; index < prefix.size; index += 1) {
        if (view.data[index] != prefix.data[index]) return false;
    }
    return true;
}

template <typename T>
[[nodiscard]] constexpr bool begins_with(Basic_String_View<T> view, T prefix) noexcept {
    NOSTD_ASSERT(view.data != nullptr || view.size == 0);
    return view.size > 0 && view.data[0] == prefix;
}

template <Is_Character T>
[[nodiscard]] constexpr bool begins_with_nocase(
        Basic_String_View<T> view,
        Identity<Basic_String_View<T>> prefix) noexcept {
    NOSTD_ASSERT(view.data != nullptr || view.size == 0);
    NOSTD_ASSERT(prefix.data != nullptr || prefix.size == 0);

    usize view_index   = 0;
    usize prefix_index = 0;
    while (prefix_index < prefix.size) {
        if (view_index >= view.size) return false;
        const Decoded prefix_unit = next_code_point(create_slice(prefix.data + prefix_index, prefix.size - prefix_index));
        const Decoded view_unit   = next_code_point(create_slice(view.data + view_index, view.size - view_index));
        if (prefix_unit.size == 0 || view_unit.size == 0) return false;
        if (to_lower(prefix_unit.code_point) != to_lower(view_unit.code_point)) return false;
        prefix_index += prefix_unit.size;
        view_index += view_unit.size;
    }
    return true;
}

template <typename T>
[[nodiscard]] constexpr bool ends_with(Basic_String_View<T> view, Identity<Basic_String_View<T>> suffix) noexcept {
    NOSTD_ASSERT(view.data != nullptr || view.size == 0);
    NOSTD_ASSERT(suffix.data != nullptr || suffix.size == 0);

    if (suffix.size > view.size) return false;
    const usize start = view.size - suffix.size;
    for (usize index = 0; index < suffix.size; index += 1) {
        if (view.data[start + index] != suffix.data[index]) return false;
    }
    return true;
}

template <typename T>
[[nodiscard]] constexpr bool ends_with(Basic_String_View<T> view, T suffix) noexcept {
    NOSTD_ASSERT(view.data != nullptr || view.size == 0);
    return view.size > 0 && view.data[view.size - 1] == suffix;
}

template <Is_Character T>
[[nodiscard]] constexpr bool ends_with_nocase(
        Basic_String_View<T> view,
        Identity<Basic_String_View<T>> suffix) noexcept {
    NOSTD_ASSERT(view.data != nullptr || view.size == 0);
    NOSTD_ASSERT(suffix.data != nullptr || suffix.size == 0);

    usize view_index   = view.size;
    usize suffix_index = suffix.size;
    while (suffix_index > 0) {
        if (view_index == 0) return false;
        const Decoded suffix_unit = previous_code_point(create_slice(suffix.data, suffix_index));
        const Decoded view_unit   = previous_code_point(create_slice(view.data, view_index));
        if (suffix_unit.size == 0 || view_unit.size == 0 || suffix_unit.size > suffix_index || view_unit.size > view_index) {
            return false;
        }
        if (to_lower(suffix_unit.code_point) != to_lower(view_unit.code_point)) return false;
        suffix_index -= suffix_unit.size;
        view_index -= view_unit.size;
    }
    return true;
}

namespace detail {

template <typename T>
struct Wildcard_Atom {
    usize text    = 0;
    usize pattern = 0;
    bool matched  = false;
};

template <Is_Character T>
[[nodiscard]] constexpr usize wildcard_class_end(Basic_String_View<T> pattern, usize open) noexcept {
    usize cursor = open + 1;
    if (cursor < pattern.size &&
        (pattern.data[cursor] == static_cast<T>('!') || pattern.data[cursor] == static_cast<T>('^'))) {
        cursor += 1;
    }
    if (cursor < pattern.size && pattern.data[cursor] == static_cast<T>(']')) cursor += 1;
    while (cursor < pattern.size) {
        if (pattern.data[cursor] == static_cast<T>(']')) return cursor;
        cursor += 1;
    }
    return pattern.size;
}

template <Is_Character T>
[[nodiscard]] constexpr bool wildcard_class_contains(Basic_String_View<T> pattern, usize open, usize close, u32 code_point) noexcept {
    usize cursor  = open + 1;
    bool negated  = false;
    if (cursor < close &&
        (pattern.data[cursor] == static_cast<T>('!') || pattern.data[cursor] == static_cast<T>('^'))) {
        negated = true;
        cursor += 1;
    }

    bool found = false;
    while (cursor < close) {
        const Decoded first = next_code_point(slice(create_slice(pattern.data + cursor, close - cursor), 0));
        if (first.size == 0 || cursor + first.size > close) break;
        cursor += first.size;
        if (cursor + 1 < close && pattern.data[cursor] == static_cast<T>('-') &&
            pattern.data[cursor + 1] != static_cast<T>(']')) {
            const Decoded last = next_code_point(slice(create_slice(pattern.data + cursor + 1, close - (cursor + 1)), 0));
            if (last.size == 0) break;
            cursor += 1 + last.size;
            const u32 low  = first.code_point < last.code_point ? first.code_point : last.code_point;
            const u32 high = first.code_point < last.code_point ? last.code_point : first.code_point;
            if (code_point >= low && code_point <= high) found = true;
            continue;
        }
        if (code_point == first.code_point) found = true;
    }
    return negated ? !found : found;
}

template <Is_Character T>
[[nodiscard]] constexpr Wildcard_Atom<T> wildcard_atom(
        Basic_String_View<T> text,
        usize text_index,
        Basic_String_View<T> pattern,
        usize pattern_index) noexcept {
    Wildcard_Atom<T> atom{};
    if (pattern_index >= pattern.size || text_index >= text.size) return atom;

    const T lead = pattern.data[pattern_index];
    if (lead == static_cast<T>('*')) return atom;

    const Decoded unit = next_code_point(slice(create_slice(text.data + text_index, text.size - text_index), 0));
    if (unit.size == 0) return atom;

    if (lead == static_cast<T>('?')) {
        atom.text    = unit.size;
        atom.pattern = 1;
        atom.matched = true;
        return atom;
    }

    if (lead == static_cast<T>('[')) {
        const usize close = wildcard_class_end(pattern, pattern_index);
        if (close >= pattern.size || pattern.data[close] != static_cast<T>(']')) {
            atom.text    = unit.size;
            atom.pattern = 1;
            atom.matched = unit.code_point == static_cast<u32>('[');
            return atom;
        }
        atom.text    = unit.size;
        atom.pattern = close - pattern_index + 1;
        atom.matched = wildcard_class_contains(pattern, pattern_index, close, unit.code_point);
        return atom;
    }

    const Decoded literal = next_code_point(slice(create_slice(pattern.data + pattern_index, pattern.size - pattern_index), 0));
    if (literal.size == 0) return atom;
    atom.text    = unit.size;
    atom.pattern = literal.size;
    atom.matched = unit.code_point == literal.code_point;
    return atom;
}

} // namespace detail

// `*` is any run of code points, `?` is one code point, and `[abc]`, `[a-z]`,
// `[!abc]`, and `[^abc]` are classes. A `[` without a closing `]` is literal.
template <Is_Character T>
[[nodiscard]] constexpr bool wildcard_match(
        Basic_String_View<T> text,
        Identity<Basic_String_View<T>> pattern) noexcept {
    NOSTD_ASSERT(text.data != nullptr || text.size == 0);
    NOSTD_ASSERT(pattern.data != nullptr || pattern.size == 0);

    usize text_index    = 0;
    usize pattern_index = 0;
    usize star_pattern  = USIZE_MAX;
    usize star_text     = 0;

    while (text_index < text.size) {
        if (pattern_index < pattern.size && pattern.data[pattern_index] == static_cast<T>('*')) {
            star_pattern = pattern_index;
            star_text    = text_index;
            pattern_index += 1;
            continue;
        }

        const detail::Wildcard_Atom<T> atom = detail::wildcard_atom(text, text_index, pattern, pattern_index);
        if (atom.matched) {
            text_index += atom.text;
            pattern_index += atom.pattern;
            continue;
        }

        if (star_pattern != USIZE_MAX) {
            const Decoded unit = next_code_point(slice(create_slice(text.data + star_text, text.size - star_text), 0));
            if (unit.size == 0 || star_text + unit.size > text.size) return false;
            star_text = star_text + unit.size;
            text_index = star_text;
            pattern_index = star_pattern + 1;
            continue;
        }
        return false;
    }

    while (pattern_index < pattern.size && pattern.data[pattern_index] == static_cast<T>('*')) {
        pattern_index += 1;
    }
    return pattern_index == pattern.size;
}

template <typename T, typename U>
[[nodiscard]] constexpr usize count(Basic_String_View<T> view, const U &value) noexcept {
    return count(view.data, view.size, value);
}

template <typename T>
[[nodiscard]] constexpr bool contains(Basic_String_View<T> view, T needle) noexcept {
    return contains(view.data, view.size, needle);
}

template <typename T>
[[nodiscard]] constexpr bool contains(Basic_String_View<T> view, Identity<Basic_String_View<T>> needle) noexcept {
    return contains(view.data, view.size, needle.data, needle.size);
}

// Format related string view overloads

[[nodiscard]] constexpr Format_Check check_format(String_View text, usize argument_count) noexcept {
    return check_format(text.data, text.size, argument_count);
}

[[nodiscard]] constexpr String_View to_string_view(Format_Error error) noexcept {
    const Format_Error_Text text = get_format_error_text(error);
    return create_string_view(text.data, text.size);
}

[[nodiscard]] constexpr Runtime_Format_String runtime_format(String_View text) noexcept {
    return runtime_format(text.data, text.size);
}

template <typename Char>
[[nodiscard]] constexpr auto to_string_view(
        const Basic_Format_Buffer<Char> &buffer) noexcept -> Basic_String_View<Char> {
    if (buffer.data == nullptr || buffer.size == 0) return {};
    return create_string_view(buffer.data, buffer.size);
}

template <typename Char, usize Capacity>
[[nodiscard]] constexpr auto to_string_view(
        const Basic_Format_Text<Char, Capacity> &text) noexcept -> Basic_String_View<Char> {
    if (text.allocated != nullptr) return create_string_view(text.allocated, text.size);
    if (text.size == 0) return {};
    return create_string_view(text.data, text.size);
}

// The view aliases `text.data` and dies with that temporary buffer.
template <typename Char>
[[nodiscard]] constexpr auto to_string_view(
        const Basic_Temporary_Format<Char> &text) noexcept -> Basic_String_View<Char> {
    if (text.data == nullptr || text.size == 0) return {};
    return create_string_view(text.data, text.size);
}

template <typename Char>
constexpr void append(Basic_Format_Buffer<Char> *buffer, Basic_String_View<Char> text) noexcept {
    append(buffer, text.data, text.size);
}

template <typename Char>
constexpr void format_one(Basic_Format_Buffer<Char> *buffer, Basic_String_View<Char> value) noexcept {
    NOSTD_ASSERT(buffer != nullptr);
    append(buffer, value.data, value.size);
}

template <typename Char, Is_Character Source>
    requires (!Is_Same<Source, Char>)
constexpr void format_one(Basic_Format_Buffer<Char> *buffer, Basic_String_View<Source> value) noexcept {
    NOSTD_ASSERT(buffer != nullptr);
    NOSTD_ASSERT(value.data != nullptr || value.size == 0);
    for (usize index = 0; index < value.size; index += 1) {
        append_code_unit(buffer, value.data[index]);
    }
}

template <Is_Character Char, usize N>
[[nodiscard]] constexpr auto align_left(
        const Char (&literal)[N],
        usize width,
        char fill = ' ') noexcept -> Formatted_Aligned<Basic_String_View<Char>> {
    return align_left(Basic_String_View<Char>{literal}, width, fill);
}

template <Is_Character Char, usize N>
[[nodiscard]] constexpr auto align_right(
        const Char (&literal)[N],
        usize width,
        char fill = ' ') noexcept -> Formatted_Aligned<Basic_String_View<Char>> {
    return align_right(Basic_String_View<Char>{literal}, width, fill);
}

template <Is_Character Char, usize N>
[[nodiscard]] constexpr auto align_center(
        const Char (&literal)[N],
        usize width,
        char fill = ' ') noexcept -> Formatted_Aligned<Basic_String_View<Char>> {
    return align_center(Basic_String_View<Char>{literal}, width, fill);
}

template <Is_Character T>
[[nodiscard]] constexpr u64 fnv1a_hash(Basic_String_View<T> text, u64 hash = FNV_64_OFFSET_BIAS) noexcept {
    return detail::hash_units<detail::Byte_Hash_Kind::FNV1A_64>(text.data, text.size, hash);
}

template <Is_Character T>
[[nodiscard]] constexpr u32 fnv1a_hash32(Basic_String_View<T> text, u32 hash = FNV_32_OFFSET_BIAS) noexcept {
    return detail::hash_units<detail::Byte_Hash_Kind::FNV1A_32>(text.data, text.size, hash);
}

// FNV-1a of the code units, little-endian per unit. The view's size is the
// length, so a trailing NUL is included only when it is inside that size.
// The aliases are not templates so another string type can convert here.
// Deduction does not consider that conversion.
template <Is_Character T>
[[nodiscard]] constexpr bool is_sorted(Basic_String_View<T> text) noexcept {
    return is_sorted(text.data, text.size);
}

template <Is_Character T, typename Less>
    requires Is_Less_Function<Less, T>
[[nodiscard]] constexpr bool is_sorted(Basic_String_View<T> text, const Less &less) noexcept {
    return is_sorted(text.data, text.size, less);
}

template <Is_Character T>
[[nodiscard]] constexpr u64 hash(Basic_String_View<T> text) noexcept {
    return fnv1a_hash(text);
}

[[nodiscard]] constexpr u64 hash(String_View text) noexcept {
    return fnv1a_hash(text);
}

[[nodiscard]] constexpr u64 hash(String_View8 text) noexcept {
    return fnv1a_hash(text);
}

[[nodiscard]] constexpr u64 hash(String_View16 text) noexcept {
    return fnv1a_hash(text);
}

[[nodiscard]] constexpr u64 hash(String_View32 text) noexcept {
    return fnv1a_hash(text);
}

[[nodiscard]] constexpr u64 hash(String_ViewW text) noexcept {
    return fnv1a_hash(text);
}

} // namespace nostd
