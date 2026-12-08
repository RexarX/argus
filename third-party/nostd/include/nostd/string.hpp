#pragma once

#include <nostd/algorithm.hpp>
#include <nostd/array.hpp>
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
#include <nostd/string_view.hpp>
#include <nostd/types.hpp>
#include <nostd/unicode.hpp>

namespace nostd {

// First automatic growth lands here, then capacity doubles. The NUL slot is extra.
inline constexpr usize STRING_MIN_CAPACITY = 8;

template <Is_Character T>
struct Basic_String {
    T *data             = nullptr;
    usize size          = 0;
    usize capacity      = 0;
    // Empty until init() or the first growing call, which stores get_allocator().
    Allocator allocator;

    [[nodiscard]] constexpr T &operator[](usize index) noexcept;
    [[nodiscard]] constexpr const T &operator[](usize index) const noexcept;
    [[nodiscard]] constexpr operator Basic_String_View<T>() const noexcept;
};

template <Is_Character T, usize N>
struct Basic_Static_String {
    static_assert(N > 0, "Static_String capacity must be greater than 0!");

    // One extra unit holds the trailing NUL. capacity is N.
    T data[N + 1] = {};
    usize size    = 0;

    [[nodiscard]] constexpr T &operator[](usize index) noexcept;
    [[nodiscard]] constexpr const T &operator[](usize index) const noexcept;
    [[nodiscard]] constexpr operator Basic_String_View<T>() const noexcept;
};

using String   = Basic_String<char>;
using String8  = Basic_String<char8>;
using String16 = Basic_String<char16>;
using String32 = Basic_String<char32>;
using StringW  = Basic_String<wchar>;

template <usize N>
using Static_String = Basic_Static_String<char, N>;

template <usize N>
using Static_String8 = Basic_Static_String<char8, N>;

template <usize N>
using Static_String16 = Basic_Static_String<char16, N>;

template <usize N>
using Static_String32 = Basic_Static_String<char32, N>;

template <usize N>
using Static_StringW = Basic_Static_String<wchar, N>;

template <Is_Character T>
[[nodiscard]] constexpr T &Basic_String<T>::operator[](usize index) noexcept {
    NOSTD_ASSERT(data != nullptr);
    if (index >= size) [[unlikely]] {
        NOSTD_ASSERT(false, "String index (%) is out of bounds (size: %)!", index, size);
        NOSTD_PANIC("String index is out of bounds!");
    }
    return data[index];
}

template <Is_Character T>
[[nodiscard]] constexpr const T &Basic_String<T>::operator[](usize index) const noexcept {
    NOSTD_ASSERT(data != nullptr);
    if (index >= size) [[unlikely]] {
        NOSTD_ASSERT(false, "String index (%) is out of bounds (size: %)!", index, size);
        NOSTD_PANIC("String index is out of bounds!");
    }
    return data[index];
}

template <Is_Character T>
[[nodiscard]] constexpr Basic_String<T>::operator Basic_String_View<T>() const noexcept {
    return create_string_view(data, size);
}

template <Is_Character T, usize N>
[[nodiscard]] constexpr T &Basic_Static_String<T, N>::operator[](usize index) noexcept {
    if (index >= size) [[unlikely]] {
        NOSTD_ASSERT(false, "String index (%) is out of bounds (size: %)!", index, size);
        NOSTD_PANIC("String index is out of bounds!");
    }
    return data[index];
}

template <Is_Character T, usize N>
[[nodiscard]] constexpr const T &Basic_Static_String<T, N>::operator[](usize index) const noexcept {
    if (index >= size) [[unlikely]] {
        NOSTD_ASSERT(false, "String index (%) is out of bounds (size: %)!", index, size);
        NOSTD_PANIC("String index is out of bounds!");
    }
    return data[index];
}

template <Is_Character T>
[[nodiscard]] constexpr T *try_get(Basic_String<T> *string, usize index) noexcept {
    NOSTD_ASSERT(string != nullptr);
    if (index >= string->size) return nullptr;
    NOSTD_ASSERT(string->data != nullptr);
    return string->data + index;
}

template <Is_Character T>
[[nodiscard]] constexpr const T *try_get(const Basic_String<T> &string, usize index) noexcept {
    if (index >= string.size) return nullptr;
    NOSTD_ASSERT(string.data != nullptr);
    return string.data + index;
}

template <Is_Character T, usize N>
[[nodiscard]] constexpr T *try_get(Basic_Static_String<T, N> *string, usize index) noexcept {
    NOSTD_ASSERT(string != nullptr);
    if (index >= string->size) return nullptr;
    return string->data + index;
}

template <Is_Character T, usize N>
[[nodiscard]] constexpr const T *try_get(const Basic_Static_String<T, N> &string, usize index) noexcept {
    if (index >= string.size) return nullptr;
    return string.data + index;
}

template <Is_Character T, usize N>
[[nodiscard]] constexpr Basic_Static_String<T, N>::operator Basic_String_View<T>() const noexcept {
    return create_string_view(data, size);
}

namespace detail {

template <Is_Character T>
struct Empty_CString {
    static constexpr T value[1] = {};
};

template <Is_Character T>
struct Borrowed_Text {
    const T *data = nullptr;
    usize size    = 0;
    T *owned      = nullptr;
    Allocator allocator;
};

[[nodiscard]] constexpr bool string_replaced_size(
        usize old_size,
        usize count,
        usize old_length,
        usize new_length,
        usize *result) noexcept {
    NOSTD_ASSERT(result != nullptr);

    if (new_length >= old_length) {
        usize extra = 0;
        if (!try_multiply(&extra, count, new_length - old_length)) [[unlikely]] {
            return false;
        }
        return try_add(result, old_size, extra);
    }

    usize shrink = 0;
    if (!try_multiply(&shrink, count, old_length - new_length)) [[unlikely]] {
        return false;
    }
    return try_subtract(result, old_size, shrink);
}

// At compile time the allocator is left empty. any_* ignores it and uses new/delete.
template <Is_Character T>
constexpr void remember_allocator(Basic_String<T> *string) noexcept {
    if (is_valid(string->allocator)) [[likely]] {
        return;
    }
    if consteval {
        return;
    }
    string->allocator = get_allocator();
    NOSTD_ASSERT(is_valid(string->allocator));
}

template <Is_Character T>
constexpr void terminate(Basic_String<T> *string) noexcept {
    if (string->data != nullptr) string->data[string->size] = T{};
}

template <Is_Character T, usize N>
constexpr void terminate(Basic_Static_String<T, N> *string) noexcept {
    string->data[string->size] = T{};
}

// Rotates [data, data + count) right by `amount`. `amount` must be < count.
template <Is_Character T>
constexpr void rotate_right(T *data, usize count, usize amount) noexcept {
    if (amount == 0 || amount >= count) [[unlikely]] {
        return;
    }
    reverse(data, count);
    reverse(data, amount);
    reverse(data + amount, count - amount);
}

// At compile time `allocator` is ignored and storage comes from new/delete.
template <Is_Character T>
[[nodiscard]] constexpr auto borrow_text(
        Allocator allocator,
        const T *base,
        usize base_count,
        const T *text,
        usize text_size) noexcept -> Borrowed_Text<T> {
    Borrowed_Text<T> borrowed{};
    borrowed.data = text;
    borrowed.size = text_size;
    if (text_size == 0) [[unlikely]] {
        return borrowed;
    }

    bool overlaps = false;
    if (base != nullptr && base_count > 0) {
        usize base_bytes = 0;
        usize text_bytes = 0;
        if (!try_multiply(&base_bytes, base_count, sizeof(T)) || !try_multiply(&text_bytes, text_size, sizeof(T))) [[unlikely]] {
            overlaps = true;
        } else {
            overlaps = elements_overlap(base, base_count, text, text_size);
        }
    }
    if (!overlaps) [[likely]] {
        return borrowed;
    }

    if !consteval {
        NOSTD_ASSERT(is_valid(allocator));
    }
    borrowed.owned = any_allocate_array<T>(allocator, text_size);
    if (borrowed.owned == nullptr) [[unlikely]] {
        NOSTD_PANIC("String allocation failed!");
    }
    copy(borrowed.owned, text, text_size);
    borrowed.data      = borrowed.owned;
    borrowed.allocator = allocator;
    return borrowed;
}

// At compile time the stored allocator is ignored and storage comes from new/delete.
template <Is_Character T>
constexpr void release_text(Borrowed_Text<T> *borrowed) noexcept {
    NOSTD_ASSERT(borrowed != nullptr);
    if (borrowed->owned != nullptr) any_free_array(borrowed->allocator, borrowed->owned);
    *borrowed = {};
}

template <Is_Character T>
[[nodiscard]] constexpr usize count_matches(Basic_String_View<T> text, Basic_String_View<T> pattern) noexcept {
    usize count  = 0;
    usize cursor = 0;
    while (cursor < text.size) {
        const Find_Index match = find_index(text, pattern, cursor);
        if (!match.found) break;
        count += 1;
        cursor = match.index + pattern.size;
    }
    return count;
}

// `data` must already have room for `new_size` units plus a trailing NUL.
template <Is_Character T>
constexpr void replace_matches(
        T *data,
        usize *size,
        Basic_String_View<T> pattern,
        Basic_String_View<T> replacement,
        usize new_size) noexcept {
    if (replacement.size <= pattern.size) {
        usize write = 0;
        usize read  = 0;
        while (true) {
            const Find_Index match = find_index(create_string_view(data, *size), pattern, read);
            if (!match.found) {
                move(data + write, data + read, *size - read);
                write += *size - read;
                break;
            }

            const usize gap = match.index - read;
            move(data + write, data + read, gap);
            write += gap;
            copy(data + write, replacement.data, replacement.size);
            write += replacement.size;
            read = match.index + pattern.size;
        }
        *size = write;
        return;
    }

    usize gap_end   = *size;
    usize write_end = new_size;
    while (true) {
        NOSTD_ASSERT(write_end >= gap_end);
        const Find_Index match = find_index_from_right(create_string_view(data, gap_end), pattern);
        if (!match.found) break;

        const usize match_end = match.index + pattern.size;
        const usize tail      = gap_end - match_end;
        write_end -= tail;
        move(data + write_end, data + match_end, tail);
        write_end -= replacement.size;
        copy(data + write_end, replacement.data, replacement.size);
        gap_end = match.index;
    }
    NOSTD_ASSERT(write_end == gap_end);
    *size = new_size;
}

template <Is_Character T>
[[nodiscard]] constexpr usize encode_code_point(u32 code_point, T *destination, usize capacity) noexcept {
    NOSTD_ASSERT(destination != nullptr || capacity == 0);
    if constexpr (sizeof(T) >= 4) {
        if (capacity < 1) return 0;
        destination[0] = static_cast<T>(sanitize_scalar(code_point));
        return 1;
    } else if constexpr (sizeof(T) == 2) {
        char16 units[2]   = {};
        const usize count = encode_utf16(code_point, create_slice(units, 2));
        if (count == 0 || count > capacity) return 0;
        for (usize index = 0; index < count; index += 1) {
            destination[index] = static_cast<T>(units[index]);
        }
        return count;
    } else {
        char units[4]     = {};
        const usize count = encode_utf8(code_point, create_slice(units, 4));
        if (count == 0 || count > capacity) return 0;
        for (usize index = 0; index < count; index += 1) {
            destination[index] = static_cast<T>(static_cast<unsigned char>(units[index]));
        }
        return count;
    }
}

template <Is_Character T>
constexpr void reserve_extra(Basic_String<T> *string, usize extra) noexcept;

} // namespace detail

template <Is_Character T>
constexpr void reserve(Basic_String<T> *string, usize capacity) noexcept;

template <Is_Character T>
constexpr void append(Basic_String<T> *string, Identity<Basic_String_View<T>> text) noexcept;

// At compile time `allocator` is ignored and storage comes from new/delete.
template <Is_Character T>
constexpr void init(Basic_String<T> *string, Allocator allocator = get_allocator(), usize capacity = 0) noexcept {
    NOSTD_ASSERT(string != nullptr);
    NOSTD_ASSERT(string->data == nullptr, "String is already initialized!");
    if !consteval {
        NOSTD_ASSERT(is_valid(allocator));
    }

    string->size      = 0;
    string->capacity  = 0;
    string->allocator = allocator;
    if (capacity > 0) reserve(string, capacity);
}

// At compile time `allocator` is ignored and storage comes from new/delete.
template <Is_Character T>
constexpr void init_with_allocator(Basic_String<T> *string, Allocator allocator = get_allocator()) noexcept {
    NOSTD_ASSERT(string != nullptr);
    NOSTD_ASSERT(string->data == nullptr, "String is already initialized!");
    if !consteval {
        NOSTD_ASSERT(is_valid(allocator));
    }

    init(string, allocator, 0);
}

template <Is_Character T>
constexpr void init_with_capacity(Basic_String<T> *string, usize capacity) noexcept {
    NOSTD_ASSERT(string != nullptr);
    NOSTD_ASSERT(string->data == nullptr, "String is already initialized!");
    init(string, get_allocator(), capacity);
}

// At compile time `allocator` is ignored and storage comes from new/delete.
template <Is_Character T>
[[nodiscard]] constexpr auto create_string(
        Basic_String_View<T> text,
        Allocator allocator = get_allocator()) noexcept -> Basic_String<T> {
    Basic_String<T> string{};
    init(&string, allocator, text.size);
    append(&string, text);
    return string;
}

// At compile time `allocator` is ignored and storage comes from new/delete.
template <Is_Character T, usize N>
[[nodiscard]] constexpr auto create_string(
        const T (&literal)[N],
        Allocator allocator = get_allocator()) noexcept -> Basic_String<T> {
    return create_string(Basic_String_View<T>(literal), allocator);
}

// A reference keeps a string literal from decaying to const T * and matching this too.
// At compile time `allocator` is ignored and storage comes from new/delete.
template <typename Pointer>
    requires (Is_Pointer<Remove_CVRef_Type<Pointer>> &&
              Is_Character<Remove_Pointer_Type<Remove_CVRef_Type<Pointer>>>)
[[nodiscard]] constexpr auto create_string(const Pointer &cstring, Allocator allocator = get_allocator()) noexcept
        -> Basic_String<Remove_CV_Type<Remove_Pointer_Type<Remove_CVRef_Type<Pointer>>>> {
    using Character = Remove_CV_Type<Remove_Pointer_Type<Remove_CVRef_Type<Pointer>>>;
    return create_string(Basic_String_View<Character>(cstring), allocator);
}

// At compile time `allocator` is ignored and storage comes from new/delete.
template <Is_Character T>
[[nodiscard]] constexpr auto create_string(
        const Basic_String<T> &text,
        Allocator allocator = get_allocator()) noexcept -> Basic_String<T> {
    return create_string(create_string_view(text.data, text.size), allocator);
}

// At compile time `allocator` is ignored and storage comes from new/delete.
template <Is_Character T, usize N>
[[nodiscard]] constexpr auto create_string(
        const Basic_Static_String<T, N> &text,
        Allocator allocator = get_allocator()) noexcept -> Basic_String<T> {
    return create_string(create_string_view(text.data, text.size), allocator);
}

// At compile time the stored allocator is ignored and storage comes from new/delete.
template <Is_Character T>
constexpr void destroy(Basic_String<T> *string) noexcept {
    NOSTD_ASSERT(string != nullptr);

    if (string->data != nullptr) {
        if !consteval {
            NOSTD_ASSERT(is_valid(string->allocator));
        }
        any_free_array(string->allocator, string->data);
    }
    *string = {};
}

template <Is_Character T>
constexpr void clear(Basic_String<T> *string) noexcept {
    NOSTD_ASSERT(string != nullptr);
    string->size = 0;
    detail::terminate(string);
}

template <Is_Character T, usize N>
constexpr void clear(Basic_Static_String<T, N> *string) noexcept {
    NOSTD_ASSERT(string != nullptr);
    string->size = 0;
    detail::terminate(string);
}

// At compile time the stored allocator is ignored and storage comes from new/delete.
template <Is_Character T>
[[nodiscard]] constexpr bool try_reserve(Basic_String<T> *string, usize capacity) noexcept {
    NOSTD_ASSERT(string != nullptr);
    NOSTD_ASSERT(string->size <= string->capacity);
    if (capacity <= string->capacity) return true;
    // The allocation is capacity + 1 so the NUL has a slot.
    usize new_count = 0;
    if (!try_add(&new_count, capacity, usize{1})) [[unlikely]] {
        return false;
    }

    detail::remember_allocator(string);
    const usize old_count = string->data == nullptr ? 0 : string->capacity + 1;
    T *memory = any_resize_array(string->allocator, string->data, old_count, new_count);
    if (memory == nullptr) [[unlikely]] {
        return false;
    }

    string->data     = memory;
    string->capacity = capacity;
    if (old_count == 0) string->data[string->size] = T{};
    return true;
}

template <Is_Character T>
constexpr void reserve(Basic_String<T> *string, usize capacity) noexcept {
    if (try_reserve(string, capacity)) [[likely]] {
        return;
    }
    NOSTD_PANIC("String allocation failed!");
}

// Drops spare capacity and keeps the trailing NUL. Size 0 frees the buffer.
template <Is_Character T>
[[nodiscard]] constexpr bool try_shrink_to_fit(Basic_String<T> *string) noexcept {
    NOSTD_ASSERT(string != nullptr);
    NOSTD_ASSERT(string->size <= string->capacity);
    if (string->capacity == string->size) return true;

    detail::remember_allocator(string);
    if (string->size == 0) {
        any_free_array(string->allocator, string->data);
        string->data     = nullptr;
        string->capacity = 0;
        return true;
    }

    usize new_count = 0;
    if (!try_add(&new_count, string->size, usize{1})) [[unlikely]] {
        return false;
    }

    const usize old_count = string->capacity + 1;
    T *memory = any_resize_array(string->allocator, string->data, old_count, new_count);
    if (memory == nullptr) [[unlikely]] {
        return false;
    }

    string->data     = memory;
    string->capacity = string->size;
    detail::terminate(string);
    return true;
}

template <Is_Character T>
constexpr void shrink_to_fit(Basic_String<T> *string) noexcept {
    if (try_shrink_to_fit(string)) [[likely]] {
        return;
    }
    NOSTD_PANIC("String allocation failed!");
}

namespace detail {

template <Is_Character T>
constexpr void reserve_extra(Basic_String<T> *string, usize extra) noexcept {
    usize required = 0;
    if (!try_add(&required, string->size, extra)) [[unlikely]] {
        NOSTD_ASSERT(false, "String size overflow: size (%) + extra (%)!", string->size, extra);
        NOSTD_PANIC("String size overflow!");
    }
    if (required <= string->capacity) [[likely]] {
        return;
    }
    reserve(string, grow_capacity(string->capacity, required, STRING_MIN_CAPACITY));
}

} // namespace detail

template <Is_Character T>
constexpr void append(Basic_String<T> *string, T value) noexcept {
    NOSTD_ASSERT(string != nullptr);

    detail::reserve_extra(string, 1);
    string->data[string->size] = value;
    string->size += 1;
    detail::terminate(string);
}

template <Is_Character T>
constexpr void append(Basic_String<T> *string, Identity<Basic_String_View<T>> text) noexcept {
    NOSTD_ASSERT(string != nullptr);
    NOSTD_ASSERT(text.data != nullptr || text.size == 0);
    if (text.size == 0) [[unlikely]] {
        return;
    }

    detail::remember_allocator(string);
    const usize allocation            = string->data == nullptr ? 0 : string->capacity + 1;
    detail::Borrowed_Text<T> borrowed = detail::borrow_text(
            string->allocator, string->data, allocation, text.data, text.size);
    detail::reserve_extra(string, borrowed.size);
    copy(string->data + string->size, borrowed.data, borrowed.size);
    string->size += borrowed.size;
    detail::terminate(string);
    detail::release_text(&borrowed);
}

template <Is_Character T>
constexpr void append_code_point(Basic_String<T> *string, u32 code_point) noexcept {
    NOSTD_ASSERT(string != nullptr);

    T units[4]        = {};
    const usize count = detail::encode_code_point(code_point, units, 4);
    NOSTD_ASSERT(count > 0);
    append(string, create_string_view(units, count));
}

template <Is_Character T>
constexpr void insert(Basic_String<T> *string, usize index, Identity<Basic_String_View<T>> text) noexcept {
    NOSTD_ASSERT(string != nullptr);
    NOSTD_ASSERT(text.data != nullptr || text.size == 0);
    if (index > string->size) [[unlikely]] {
        NOSTD_ASSERT(false, "String index (%) is out of bounds (size: %)!", index, string->size);
        NOSTD_PANIC("String index is out of bounds!");
    }
    if (text.size == 0) [[unlikely]] {
        return;
    }

    detail::remember_allocator(string);
    const usize allocation            = string->data == nullptr ? 0 : string->capacity + 1;
    detail::Borrowed_Text<T> borrowed = detail::borrow_text(
            string->allocator, string->data, allocation, text.data, text.size);
    detail::reserve_extra(string, borrowed.size);
    shift(string->data + index, string->size - index, static_cast<ssize>(borrowed.size));
    copy(string->data + index, borrowed.data, borrowed.size);
    string->size += borrowed.size;
    detail::terminate(string);
    detail::release_text(&borrowed);
}

template <Is_Character T>
constexpr void remove(Basic_String<T> *string, usize index, usize count) noexcept {
    NOSTD_ASSERT(string != nullptr);
    if (index > string->size) [[unlikely]] {
        NOSTD_ASSERT(false, "String index (%) is out of bounds (size: %)!", index, string->size);
        NOSTD_PANIC("String index is out of bounds!");
    }
    if (count > string->size - index) [[unlikely]] {
        NOSTD_ASSERT(false, "Count (%) exceeds string size (%) at index (%)!", count, string->size, index);
        NOSTD_PANIC("Count exceeds string size at index!");
    }
    if (count == 0) [[unlikely]] {
        return;
    }

    shift(string->data + index + count, string->size - index - count, -static_cast<ssize>(count));
    string->size -= count;
    detail::terminate(string);
}

template <Is_Character T>
constexpr void truncate(Basic_String<T> *string, usize size) noexcept {
    NOSTD_ASSERT(string != nullptr);
    if (size > string->size) [[unlikely]] {
        NOSTD_ASSERT(false, "String truncate size (%) exceeds string size (%)!", size, string->size);
        NOSTD_PANIC("String truncate exceeds size!");
    }
    string->size = size;
    detail::terminate(string);
}

// At compile time the stored allocator is ignored and storage comes from new/delete.
template <Is_Character T>
[[nodiscard]] constexpr usize replace_all(
        Basic_String<T> *string,
        Identity<Basic_String_View<T>> pattern,
        Identity<Basic_String_View<T>> replacement) noexcept {
    NOSTD_ASSERT(string != nullptr);
    NOSTD_ASSERT(pattern.data != nullptr || pattern.size == 0);
    NOSTD_ASSERT(replacement.data != nullptr || replacement.size == 0);
    if (pattern.size == 0) [[unlikely]] {
        NOSTD_ASSERT(false, "replace_all() expects a non-empty pattern!");
        NOSTD_PANIC("replace_all() expects a non-empty pattern!");
    }

    detail::remember_allocator(string);
    const usize allocation            = string->data == nullptr ? 0 : string->capacity + 1;
    detail::Borrowed_Text<T> old_text = detail::borrow_text(
            string->allocator, string->data, allocation, pattern.data, pattern.size);
    detail::Borrowed_Text<T> new_text = detail::borrow_text(
            string->allocator, string->data, allocation, replacement.data, replacement.size);
    const Basic_String_View<T> old_view = create_string_view(old_text.data, old_text.size);
    const Basic_String_View<T> new_view = create_string_view(new_text.data, new_text.size);

    const usize count = detail::count_matches(create_string_view(string->data, string->size), old_view);
    if (count == 0) {
        detail::release_text(&old_text);
        detail::release_text(&new_text);
        return 0;
    }

    usize new_size = 0;
    if (!detail::string_replaced_size(string->size, count, old_view.size, new_view.size, &new_size)) [[unlikely]] {
        detail::release_text(&old_text);
        detail::release_text(&new_text);
        NOSTD_ASSERT(
                false,
                "String size overflow (size: %, matches: %, pattern: %, replacement: %)!",
                string->size,
                count,
                old_view.size,
                new_view.size);
        NOSTD_PANIC("String size overflow!");
    }
    if (new_size > string->capacity) {
        reserve(string, grow_capacity(string->capacity, new_size, STRING_MIN_CAPACITY));
    }
    detail::replace_matches(string->data, &string->size, old_view, new_view, new_size);
    detail::terminate(string);
    detail::release_text(&old_text);
    detail::release_text(&new_text);
    return count;
}

// At compile time `allocator` is ignored and storage comes from new/delete.
template <typename Part, Is_Character T>
[[nodiscard]] constexpr auto join(
        Slice<Part> parts,
        Basic_String_View<T> separator,
        Allocator allocator = get_allocator()) noexcept -> Basic_String<T> {
    static_assert(
            Is_Same<Remove_Const_Type<Part>, Basic_String_View<T>>,
            "join() expects a slice of string views!");
    if !consteval {
        NOSTD_ASSERT(is_valid(allocator));
    }
    NOSTD_ASSERT(parts.data != nullptr || parts.size == 0);
    NOSTD_ASSERT(separator.data != nullptr || separator.size == 0);

    usize total = 0;
    for (usize index = 0; index < parts.size; index += 1) {
        if (!try_add(&total, total, parts[index].size)) [[unlikely]] {
            NOSTD_ASSERT(false, "String size overflow (total: %, part: %)!", total, parts[index].size);
            NOSTD_PANIC("String size overflow!");
        }
        if (index + 1 < parts.size && !try_add(&total, total, separator.size)) [[unlikely]] {
            NOSTD_ASSERT(false, "String size overflow (total: %, separator: %)!", total, separator.size);
            NOSTD_PANIC("String size overflow!");
        }
    }

    Basic_String<T> result{};
    init(&result, allocator, total);
    for (usize index = 0; index < parts.size; index += 1) {
        append(&result, parts[index]);
        if (index + 1 < parts.size) append(&result, separator);
    }
    return result;
}

// Empty pieces stay, so "a,,b" yields three views. The pieces refer to `text`.
template <Is_Character T>
[[nodiscard]] constexpr auto split(
        Basic_String_View<T> text,
        T separator,
        Allocator allocator = get_allocator()) noexcept -> Array<Basic_String_View<T>> {
    NOSTD_ASSERT(text.data != nullptr || text.size == 0);
    if !consteval {
        NOSTD_ASSERT(is_valid(allocator));
    }

    Array<Basic_String_View<T>> parts{};
    init(&parts, 0, allocator);
    usize start = 0;
    for (usize index = 0; index < text.size; index += 1) {
        if (text.data[index] != separator) continue;
        append(&parts, slice(text, start, index - start));
        start = index + 1;
    }
    append(&parts, slice(text, start));
    return parts;
}

// Empty pieces stay. An empty separator is a caller mistake.
template <Is_Character T>
[[nodiscard]] constexpr auto split(
        Basic_String_View<T> text,
        Identity<Basic_String_View<T>> separator,
        Allocator allocator = get_allocator()) noexcept -> Array<Basic_String_View<T>> {
    NOSTD_ASSERT(text.data != nullptr || text.size == 0);
    NOSTD_ASSERT(separator.data != nullptr || separator.size == 0);
    NOSTD_ASSERT(separator.size != 0, "Split separator is empty!");
    if (separator.size == 0) [[unlikely]] {
        NOSTD_PANIC("Split separator is empty!");
    }
    if !consteval {
        NOSTD_ASSERT(is_valid(allocator));
    }

    Array<Basic_String_View<T>> parts{};
    init(&parts, 0, allocator);
    usize start = 0;
    while (start <= text.size) {
        const Basic_String_View<T> tail = slice(text, start);
        const Find_Index found          = find_index(tail, separator);
        if (!found.found) {
            append(&parts, tail);
            break;
        }
        append(&parts, slice(tail, 0, found.index));
        start += found.index + separator.size;
    }
    return parts;
}

template <Is_Character T>
constexpr void normalize_line_endings(T *data, usize *size) noexcept {
    NOSTD_ASSERT(data != nullptr || *size == 0);
    NOSTD_ASSERT(size != nullptr);
    usize write = 0;
    for (usize read = 0; read < *size; read += 1) {
        if (data[read] == static_cast<T>('\r')) {
            if (read + 1 < *size && data[read + 1] == static_cast<T>('\n')) read += 1;
            data[write] = static_cast<T>('\n');
        } else {
            data[write] = data[read];
        }
        write += 1;
    }
    *size = write;
}

template <Is_Character T>
constexpr void normalize_line_endings(Basic_String<T> *text) noexcept {
    NOSTD_ASSERT(text != nullptr);
    normalize_line_endings(text->data, &text->size);
    detail::terminate(text);
}

template <Is_Character T, usize N>
constexpr void normalize_line_endings(Basic_Static_String<T, N> *text) noexcept {
    NOSTD_ASSERT(text != nullptr);
    normalize_line_endings(text->data, &text->size);
    detail::terminate(text);
}

template <Is_Character T, usize N>
[[nodiscard]] constexpr bool try_append(Basic_Static_String<T, N> *string, T value) noexcept {
    NOSTD_ASSERT(string != nullptr);
    NOSTD_ASSERT(string->size <= N, "String size (%) exceeds capacity (%)!", string->size, N);
    if (string->size >= N) [[unlikely]] {
        return false;
    }

    string->data[string->size] = value;
    string->size += 1;
    detail::terminate(string);
    return true;
}

template <Is_Character T, usize N>
[[nodiscard]] constexpr bool try_append(
        Basic_Static_String<T, N> *string,
        Identity<Basic_String_View<T>> text) noexcept {
    NOSTD_ASSERT(string != nullptr);
    NOSTD_ASSERT(text.data != nullptr || text.size == 0);
    NOSTD_ASSERT(string->size <= N, "String size (%) exceeds capacity (%)!", string->size, N);
    if (text.size == 0) [[unlikely]] {
        return true;
    }
    if (text.size > N - string->size) [[unlikely]] {
        return false;
    }

    if (elements_overlap(string->data + string->size, text.size, text.data, text.size)) {
        move(string->data + string->size, text.data, text.size);
    } else {
        copy(string->data + string->size, text.data, text.size);
    }
    string->size += text.size;
    detail::terminate(string);
    return true;
}

template <Is_Character T, usize N>
constexpr void append(Basic_Static_String<T, N> *string, T value) noexcept {
    if (try_append(string, value)) [[likely]] {
        return;
    }
    NOSTD_ASSERT(false, "String is full (size: %, capacity: %)!", string->size, N);
    NOSTD_PANIC("String is full!");
}

template <Is_Character T, usize N>
constexpr void append(Basic_Static_String<T, N> *string, Identity<Basic_String_View<T>> text) noexcept {
    if (try_append(string, text)) [[likely]] {
        return;
    }
    NOSTD_ASSERT(
            false,
            "Cannot append text of size (%) to string of size (%) with capacity (%)!",
            text.size,
            string->size,
            N);
    NOSTD_PANIC("Not enough capacity to append text to string!");
}

template <Is_Character T, usize N>
constexpr void append_code_point(Basic_Static_String<T, N> *string, u32 code_point) noexcept {
    NOSTD_ASSERT(string != nullptr);
    NOSTD_ASSERT(string->size <= N, "String size (%) exceeds capacity (%)!", string->size, N);

    T units[4]        = {};
    const usize count = detail::encode_code_point(code_point, units, 4);
    NOSTD_ASSERT(count > 0);
    if (count > N - string->size) [[unlikely]] {
        NOSTD_ASSERT(
                false,
                "Not enough capacity for (%) code units (size: %, capacity: %)!",
                count,
                string->size,
                N);
        NOSTD_PANIC("Not enough capacity to append code point to string!");
    }
    append(string, create_string_view(units, count));
}

template <Is_Character T, usize N>
constexpr void insert(
        Basic_Static_String<T, N> *string,
        usize index,
        Identity<Basic_String_View<T>> text) noexcept {
    NOSTD_ASSERT(string != nullptr);
    NOSTD_ASSERT(text.data != nullptr || text.size == 0);
    NOSTD_ASSERT(string->size <= N, "String size (%) exceeds capacity (%)!", string->size, N);
    if (index > string->size) [[unlikely]] {
        NOSTD_ASSERT(false, "String index (%) is out of bounds (size: %)!", index, string->size);
        NOSTD_PANIC("String index is out of bounds!");
    }

    if (text.size == 0) [[unlikely]] {
        return;
    }
    if (text.size > N - string->size) [[unlikely]] {
        NOSTD_ASSERT(false, "Cannot insert text of size (%) into string of size (%) with capacity (%)!", text.size, string->size, N);
        NOSTD_PANIC("Not enough capacity to insert text into string!");
    }

    const bool aliases = elements_overlap(string->data, N + 1, text.data, text.size);
    if (aliases) [[unlikely]] {
        const usize count = text.size;
        if (elements_overlap(string->data + string->size, count, text.data, count)) {
            move(string->data + string->size, text.data, count);
        } else {
            copy(string->data + string->size, text.data, count);
        }
        detail::rotate_right(string->data + index, string->size - index + count, count);
    } else {
        shift(string->data + index, string->size - index, static_cast<ssize>(text.size));
        copy(string->data + index, text.data, text.size);
    }
    string->size += text.size;
    detail::terminate(string);
}

template <Is_Character T, usize N>
constexpr void remove(Basic_Static_String<T, N> *string, usize index, usize count) noexcept {
    NOSTD_ASSERT(string != nullptr);
    if (index > string->size) [[unlikely]] {
        NOSTD_ASSERT(false, "String index (%) is out of bounds (size: %)!", index, string->size);
        NOSTD_PANIC("String index is out of bounds!");
    }
    if (count > string->size - index) [[unlikely]] {
        NOSTD_ASSERT(false, "Count (%) exceeds string size (%) at index (%)!", count, string->size, index);
        NOSTD_PANIC("Count exceeds string size at index!");
    }

    if (count == 0) [[unlikely]] {
        return;
    }

    shift(string->data + index + count, string->size - index - count, -static_cast<ssize>(count));
    string->size -= count;
    detail::terminate(string);
}

template <Is_Character T, usize N>
constexpr void truncate(Basic_Static_String<T, N> *string, usize size) noexcept {
    NOSTD_ASSERT(string != nullptr);
    if (size > string->size) [[unlikely]] {
        NOSTD_ASSERT(false, "String truncate size (%) exceeds string size (%)!", size, string->size);
        NOSTD_PANIC("String truncate exceeds size!");
    }
    string->size = size;
    detail::terminate(string);
}

// At compile time `allocator` is ignored and storage comes from new/delete.
template <Is_Character T, usize N>
[[nodiscard]] constexpr usize replace_all(
        Basic_Static_String<T, N> *string,
        Identity<Basic_String_View<T>> pattern,
        Identity<Basic_String_View<T>> replacement) noexcept {
    NOSTD_ASSERT(string != nullptr);
    NOSTD_ASSERT(pattern.data != nullptr || pattern.size == 0);
    NOSTD_ASSERT(replacement.data != nullptr || replacement.size == 0);
    NOSTD_ASSERT(string->size <= N, "String size (%) exceeds capacity (%)!", string->size, N);
    if (pattern.size == 0) [[unlikely]] {
        NOSTD_ASSERT(false, "replace_all() expects a non-empty pattern!");
        NOSTD_PANIC("replace_all() expects a non-empty pattern!");
    }

    detail::Borrowed_Text<T> old_text{};
    detail::Borrowed_Text<T> new_text{};
    if consteval {
        old_text = detail::borrow_text(get_allocator(), string->data, N + 1, pattern.data, pattern.size);
        new_text = detail::borrow_text(get_allocator(), string->data, N + 1, replacement.data, replacement.size);
    } else {
        NOSTD_ASSERT(!elements_overlap(string->data, N + 1, pattern.data, pattern.size));
        NOSTD_ASSERT(!elements_overlap(string->data, N + 1, replacement.data, replacement.size));
        old_text.data = pattern.data;
        old_text.size = pattern.size;
        new_text.data = replacement.data;
        new_text.size = replacement.size;
    }
    const Basic_String_View<T> old_view = create_string_view(old_text.data, old_text.size);
    const Basic_String_View<T> new_view = create_string_view(new_text.data, new_text.size);

    const usize count = detail::count_matches(create_string_view(string->data, string->size), old_view);
    if (count == 0) {
        detail::release_text(&old_text);
        detail::release_text(&new_text);
        return 0;
    }

    usize new_size = 0;
    if (!detail::string_replaced_size(string->size, count, old_view.size, new_view.size, &new_size)) [[unlikely]] {
        detail::release_text(&old_text);
        detail::release_text(&new_text);
        NOSTD_ASSERT(
                false,
                "String size overflow (size: %, matches: %, pattern: %, replacement: %)!",
                string->size,
                count,
                old_view.size,
                new_view.size);
        NOSTD_PANIC("String size overflow!");
    }
    if (new_size > N) [[unlikely]] {
        detail::release_text(&old_text);
        detail::release_text(&new_text);
        NOSTD_ASSERT(false, "Static_String is full (new size: %, capacity: %)!", new_size, N);
        NOSTD_PANIC("Static_String is full!");
    }

    detail::replace_matches(string->data, &string->size, old_view, new_view, new_size);
    detail::terminate(string);
    detail::release_text(&old_text);
    detail::release_text(&new_text);
    return count;
}

template <Is_Character T, typename U>
[[nodiscard]] constexpr usize count(const Basic_String<T> &string, const U &value) noexcept {
    return count(string.data, string.size, value);
}

template <Is_Character T, usize N, typename U>
[[nodiscard]] constexpr usize count(const Basic_Static_String<T, N> &string, const U &value) noexcept {
    return count(static_cast<const T *>(string.data), string.size, value);
}

template <Is_Character T, typename Right>
    requires requires(const Right &value) { Basic_String_View<T>{value}; }
[[nodiscard]] constexpr bool operator==(const Basic_String<T> &left, const Right &right) noexcept {
    const Basic_String_View<T> view = right;
    return ranges_equal(left.data, left.size, view.data, view.size);
}

template <Is_Character T, typename Right>
    requires requires(const Right &value) { Basic_String_View<T>{value}; }
[[nodiscard]] constexpr bool operator!=(const Basic_String<T> &left, const Right &right) noexcept {
    return !(left == right);
}

template <Is_Character T>
[[nodiscard]] constexpr bool operator==(const Basic_String<T> &left, const Basic_String<T> &right) noexcept {
    return ranges_equal(left.data, left.size, right.data, right.size);
}

template <Is_Character T>
[[nodiscard]] constexpr bool operator!=(const Basic_String<T> &left, const Basic_String<T> &right) noexcept {
    return !(left == right);
}

template <Is_Character T, usize N, typename Right>
    requires requires(const Right &value) { Basic_String_View<T>{value}; }
[[nodiscard]] constexpr bool operator==(
        const Basic_Static_String<T, N> &left,
        const Right &right) noexcept {
    const Basic_String_View<T> view = right;
    return ranges_equal(left.data, left.size, view.data, view.size);
}

template <Is_Character T, usize N, typename Right>
    requires requires(const Right &value) { Basic_String_View<T>{value}; }
[[nodiscard]] constexpr bool operator!=(
        const Basic_Static_String<T, N> &left,
        const Right &right) noexcept {
    return !(left == right);
}

template <Is_Character T, usize N>
[[nodiscard]] constexpr bool operator==(
        const Basic_Static_String<T, N> &left,
        const Basic_Static_String<T, N> &right) noexcept {
    return ranges_equal(left.data, left.size, right.data, right.size);
}

template <Is_Character T, usize N>
[[nodiscard]] constexpr bool operator!=(
        const Basic_Static_String<T, N> &left,
        const Basic_Static_String<T, N> &right) noexcept {
    return !(left == right);
}

template <Is_Character T>
[[nodiscard]] constexpr bool is_empty(const Basic_String<T> &string) noexcept {
    return string.size == 0;
}

template <Is_Character T, usize N>
[[nodiscard]] constexpr bool is_empty(const Basic_Static_String<T, N> &string) noexcept {
    return string.size == 0;
}

template <Is_Character T, usize N>
[[nodiscard]] constexpr bool is_full(const Basic_Static_String<T, N> &string) noexcept {
    return string.size >= N;
}

template <Is_Character T, usize N>
[[nodiscard]] constexpr usize get_capacity(const Basic_Static_String<T, N> &) noexcept {
    return N;
}

template <Is_Character T>
[[nodiscard]] constexpr auto to_string_view(const Basic_String<T> &string) noexcept -> Basic_String_View<T> {
    return create_string_view(string.data, string.size);
}

template <Is_Character T, usize N>
[[nodiscard]] constexpr auto to_string_view(
        const Basic_Static_String<T, N> &string) noexcept -> Basic_String_View<T> {
    return create_string_view(string.data, string.size);
}

// Range-for requires begin() and end() to take the range by reference.
template <Is_Character T>
[[nodiscard]] constexpr T *begin(Basic_String<T> &string) noexcept {
    NOSTD_ASSERT(string.data != nullptr || string.size == 0);
    return string.data;
}

template <Is_Character T>
[[nodiscard]] constexpr const T *begin(const Basic_String<T> &string) noexcept {
    NOSTD_ASSERT(string.data != nullptr || string.size == 0);
    return string.data;
}

template <Is_Character T>
[[nodiscard]] constexpr T *end(Basic_String<T> &string) noexcept {
    NOSTD_ASSERT(string.data != nullptr || string.size == 0);
    if (string.data == nullptr) return nullptr;
    return string.data + string.size;
}

template <Is_Character T>
[[nodiscard]] constexpr const T *end(const Basic_String<T> &string) noexcept {
    NOSTD_ASSERT(string.data != nullptr || string.size == 0);
    if (string.data == nullptr) return nullptr;
    return string.data + string.size;
}

template <Is_Character T, usize N>
[[nodiscard]] constexpr T *begin(Basic_Static_String<T, N> &string) noexcept {
    return string.data;
}

template <Is_Character T, usize N>
[[nodiscard]] constexpr const T *begin(const Basic_Static_String<T, N> &string) noexcept {
    return string.data;
}

template <Is_Character T, usize N>
[[nodiscard]] constexpr T *end(Basic_Static_String<T, N> &string) noexcept {
    return string.data + string.size;
}

template <Is_Character T, usize N>
[[nodiscard]] constexpr const T *end(const Basic_Static_String<T, N> &string) noexcept {
    return string.data + string.size;
}

namespace detail {

template <Is_Character T>
bool string_format_overflow(void *user, Basic_Format_Buffer<T> *buffer, usize needed) noexcept {
    auto *string = static_cast<Basic_String<T> *>(user);
    NOSTD_ASSERT(string != nullptr);
    NOSTD_ASSERT(buffer != nullptr);
    if (needed == 0) [[unlikely]] {
        return false;
    }

    const usize required = needed - 1;
    if (required > string->capacity) {
        reserve(string, grow_capacity(string->capacity, required, STRING_MIN_CAPACITY));
    }
    buffer->data     = string->data;
    buffer->capacity = string->data == nullptr ? 0 : string->capacity + 1;
    return buffer->capacity >= needed;
}

} // namespace detail

template <Is_Character T, typename... Args>
[[nodiscard]] Format_Error format_append(
        Basic_String<T> *string,
        Identity<Format_String<Args...>> fmt,
        const Args &...args) noexcept {
    NOSTD_ASSERT(string != nullptr);

    // Do not call init(): it would write a NUL over the first stored unit.
    Basic_Format_Buffer<T> buffer{};
    buffer.data     = string->data;
    buffer.size     = string->size;
    buffer.capacity = string->data == nullptr ? 0 : string->capacity + 1;
    buffer.overflow = detail::string_format_overflow<T>;
    buffer.user     = string;

    const Format_Error error = format_to(&buffer, fmt, args...);
    string->size             = buffer.size;
    detail::terminate(string);
    return error;
}

template <Is_Character T, typename... Args>
[[nodiscard]] Format_Error format_append(
        Basic_String<T> *string,
        const Runtime_Format_String &fmt,
        const Args &...args) noexcept {
    NOSTD_ASSERT(string != nullptr);

    Basic_Format_Buffer<T> buffer{};
    buffer.data     = string->data;
    buffer.size     = string->size;
    buffer.capacity = string->data == nullptr ? 0 : string->capacity + 1;
    buffer.overflow = detail::string_format_overflow<T>;
    buffer.user     = string;

    const Format_Error error = format_to(&buffer, fmt, args...);
    string->size             = buffer.size;
    detail::terminate(string);
    return error;
}

// Builds the string from `allocator` alone. format(allocator, ...) does the same thing.
// The caller destroys the result.
template <typename... Args>
[[nodiscard]] String format_string(
        Allocator allocator,
        Identity<Format_String<Args...>> fmt,
        const Args &...args) noexcept {
    NOSTD_ASSERT(is_valid(allocator));

    String result{};
    init(&result, allocator);
    const Format_Error error = format_append(&result, fmt, args...);
    (void)error;
    return result;
}

template <typename... Args>
[[nodiscard]] String format_string(
        Allocator allocator,
        const Runtime_Format_String &fmt,
        const Args &...args) noexcept {
    NOSTD_ASSERT(is_valid(allocator));

    String result{};
    init(&result, allocator);
    const Format_Error error = format_append(&result, fmt, args...);
    (void)error;
    return result;
}

template <typename... Args>
[[nodiscard]] String format(
        Allocator allocator,
        Identity<Format_String<Args...>> fmt,
        const Args &...args) noexcept {
    return format_string(allocator, fmt, args...);
}

template <typename... Args>
[[nodiscard]] String format(
        Allocator allocator,
        const Runtime_Format_String &fmt,
        const Args &...args) noexcept {
    return format_string(allocator, fmt, args...);
}

template <Is_Character T, usize N, typename... Args>
[[nodiscard]] constexpr Format_Error format_append(
        Basic_Static_String<T, N> *string,
        Identity<Format_String<Args...>> fmt,
        const Args &...args) noexcept {
    NOSTD_ASSERT(string != nullptr);
    NOSTD_ASSERT(string->size <= N, "String size (%) exceeds capacity (%)!", string->size, N);

    Basic_Format_Buffer<T> buffer{};
    buffer.data     = string->data;
    buffer.size     = string->size;
    buffer.capacity = N + 1;

    const Format_Error error = format_to(&buffer, fmt, args...);
    string->size             = buffer.size;
    detail::terminate(string);
    return error;
}

template <Is_Character T, usize N, typename... Args>
[[nodiscard]] constexpr Format_Error format_append(
        Basic_Static_String<T, N> *string,
        const Runtime_Format_String &fmt,
        const Args &...args) noexcept {
    NOSTD_ASSERT(string != nullptr);
    NOSTD_ASSERT(string->size <= N, "String size (%) exceeds capacity (%)!", string->size, N);

    Basic_Format_Buffer<T> buffer{};
    buffer.data     = string->data;
    buffer.size     = string->size;
    buffer.capacity = N + 1;

    const Format_Error error = format_to(&buffer, fmt, args...);
    string->size             = buffer.size;
    detail::terminate(string);
    return error;
}

template <Is_Character Char>
constexpr void format_one(Basic_Format_Buffer<Char> *buffer, const Basic_String<Char> &value) noexcept {
    NOSTD_ASSERT(buffer != nullptr);
    append(buffer, value.data, value.size);
}

template <Is_Character Char, Is_Character Source>
    requires (!Is_Same<Source, Char>)
constexpr void format_one(Basic_Format_Buffer<Char> *buffer, const Basic_String<Source> &value) noexcept {
    format_one(buffer, to_string_view(value));
}

template <Is_Character Char, usize N>
constexpr void format_one(Basic_Format_Buffer<Char> *buffer, const Basic_Static_String<Char, N> &value) noexcept {
    NOSTD_ASSERT(buffer != nullptr);
    append(buffer, value.data, value.size);
}

template <Is_Character Char, Is_Character Source, usize N>
    requires (!Is_Same<Source, Char>)
constexpr void format_one(Basic_Format_Buffer<Char> *buffer, const Basic_Static_String<Source, N> &value) noexcept {
    format_one(buffer, to_string_view(value));
}

template <Is_Character T>
constexpr void sort(Basic_String<T> *text, Allocator allocator = get_allocator()) noexcept {
    NOSTD_ASSERT(text != nullptr);
    sort(text->data, text->size, allocator);
}

template <Is_Character T, typename Less>
    requires Is_Less_Function<Less, T>
constexpr void sort(Basic_String<T> *text, const Less &less, Allocator allocator = get_allocator()) noexcept {
    NOSTD_ASSERT(text != nullptr);
    sort(text->data, text->size, less, allocator);
}

template <Is_Character T, usize N>
constexpr void sort(Basic_Static_String<T, N> *text, Allocator allocator = get_allocator()) noexcept {
    NOSTD_ASSERT(text != nullptr);
    sort(text->data, text->size, allocator);
}

template <Is_Character T, usize N, typename Less>
    requires Is_Less_Function<Less, T>
constexpr void sort(Basic_Static_String<T, N> *text, const Less &less, Allocator allocator = get_allocator()) noexcept {
    NOSTD_ASSERT(text != nullptr);
    sort(text->data, text->size, less, allocator);
}

template <Is_Character T>
constexpr void stable_sort(Basic_String<T> *text, Allocator allocator = get_allocator()) noexcept {
    NOSTD_ASSERT(text != nullptr);
    stable_sort(text->data, text->size, allocator);
}

template <Is_Character T, typename Less>
    requires Is_Less_Function<Less, T>
constexpr void stable_sort(Basic_String<T> *text, const Less &less, Allocator allocator = get_allocator()) noexcept {
    NOSTD_ASSERT(text != nullptr);
    stable_sort(text->data, text->size, less, allocator);
}

template <Is_Character T, usize N>
constexpr void stable_sort(Basic_Static_String<T, N> *text, Allocator allocator = get_allocator()) noexcept {
    NOSTD_ASSERT(text != nullptr);
    stable_sort(text->data, text->size, allocator);
}

template <Is_Character T, usize N, typename Less>
    requires Is_Less_Function<Less, T>
constexpr void stable_sort(Basic_Static_String<T, N> *text, const Less &less, Allocator allocator = get_allocator()) noexcept {
    NOSTD_ASSERT(text != nullptr);
    stable_sort(text->data, text->size, less, allocator);
}

template <Is_Character T>
[[nodiscard]] constexpr bool is_sorted(const Basic_String<T> &text) noexcept {
    return is_sorted(text.data, text.size);
}

template <Is_Character T, typename Less>
    requires Is_Less_Function<Less, T>
[[nodiscard]] constexpr bool is_sorted(const Basic_String<T> &text, const Less &less) noexcept {
    return is_sorted(text.data, text.size, less);
}

template <Is_Character T, usize N>
[[nodiscard]] constexpr bool is_sorted(const Basic_Static_String<T, N> &text) noexcept {
    return is_sorted(text.data, text.size);
}

template <Is_Character T, usize N, typename Less>
    requires Is_Less_Function<Less, T>
[[nodiscard]] constexpr bool is_sorted(const Basic_Static_String<T, N> &text, const Less &less) noexcept {
    return is_sorted(text.data, text.size, less);
}

// The characters, not the capacity or the allocator.
template <Is_Character T>
[[nodiscard]] constexpr u64 hash(const Basic_String<T> &text) noexcept {
    return hash(to_string_view(text));
}

template <Is_Character T, usize N>
[[nodiscard]] constexpr u64 hash(const Basic_Static_String<T, N> &text) noexcept {
    return hash(to_string_view(text));
}

} // namespace nostd
