#pragma once

#include <nostd/algorithm.hpp>
#include <nostd/assert.hpp>
#include <nostd/checked.hpp>
#include <nostd/mem/allocator.hpp>
#include <nostd/panic.hpp>
#include <nostd/slice.hpp>
#include <nostd/types.hpp>

namespace nostd {

inline constexpr u32 UNICODE_REPLACEMENT = 0xFFFDu;
inline constexpr u32 UNICODE_MAX         = 0x10FFFFu;

struct Decoded {
    u32 code_point = UNICODE_REPLACEMENT;
    usize size     = 0;
};

[[nodiscard]] constexpr bool is_unicode_scalar(u32 code_point) noexcept {
    return code_point <= UNICODE_MAX && (code_point < 0xD800u || code_point > 0xDFFFu);
}

[[nodiscard]] constexpr u32 sanitize_scalar(u32 code_point) noexcept {
    if (is_unicode_scalar(code_point)) [[likely]] {
        return code_point;
    }
    return UNICODE_REPLACEMENT;
}

namespace detail {

[[nodiscard]] constexpr bool is_utf8_second_byte(u8 lead, u8 second) noexcept {
    if ((second & 0xC0u) != 0x80u) return false;
    if (lead == 0xE0u) return second >= 0xA0u;
    if (lead == 0xEDu) return second <= 0x9Fu;
    if (lead == 0xF0u) return second >= 0x90u;
    if (lead == 0xF4u) return second <= 0x8Fu;
    return true;
}

} // namespace detail

template <typename Unit>
[[nodiscard]] constexpr Decoded decode_utf8(Slice<Unit> text) noexcept {
    static_assert(sizeof(Unit) == 1, "decode_utf8 requires a 1-byte code unit!");

    Decoded result{};
    if (is_empty(text)) return result;

    const u8 lead = static_cast<u8>(text.data[0]);
    if (lead < 0x80u) [[likely]] {
        result.code_point = lead;
        result.size       = 1;
        return result;
    }
    if (lead < 0xC2u || lead > 0xF4u) {
        result.size = 1;
        return result;
    }

    usize need     = 2;
    u32 code_point = lead & 0x1Fu;
    if (lead >= 0xE0u) {
        need       = 3;
        code_point = lead & 0x0Fu;
    }
    if (lead >= 0xF0u) {
        need       = 4;
        code_point = lead & 0x07u;
    }

    if (text.size < 2 || !detail::is_utf8_second_byte(lead, static_cast<u8>(text.data[1]))) {
        result.size = 1;
        return result;
    }

    code_point = (code_point << 6) | (static_cast<u8>(text.data[1]) & 0x3Fu);
    for (usize index = 2; index < need; index += 1) {
        if (index >= text.size) {
            result.size = index;
            return result;
        }
        const u8 next = static_cast<u8>(text.data[index]);
        if ((next & 0xC0u) != 0x80u) {
            result.size = index;
            return result;
        }
        code_point = (code_point << 6) | (next & 0x3Fu);
    }

    result.code_point = code_point;
    result.size       = need;
    return result;
}

template <typename Unit>
[[nodiscard]] constexpr Decoded decode_utf16(Slice<Unit> text) noexcept {
    static_assert(sizeof(Unit) == 2, "decode_utf16 requires a 2-byte code unit!");

    Decoded result{};
    if (is_empty(text)) return result;

    const u32 unit = static_cast<u32>(text.data[0]);
    if (unit >= 0xDC00u && unit <= 0xDFFFu) {
        result.size = 1;
        return result;
    }
    if (unit >= 0xD800u && unit <= 0xDBFFu) {
        if (text.size < 2) {
            result.size = 1;
            return result;
        }
        const u32 low = static_cast<u32>(text.data[1]);
        if (low < 0xDC00u || low > 0xDFFFu) {
            result.size = 1;
            return result;
        }
        result.code_point = 0x10000u + ((unit - 0xD800u) << 10) + (low - 0xDC00u);
        result.size       = 2;
        return result;
    }

    result.code_point = unit;
    result.size       = 1;
    return result;
}

[[nodiscard]] constexpr usize encode_utf8(u32 code_point, Slice<char> destination) noexcept {
    code_point = sanitize_scalar(code_point);
    usize need = 1;
    if (code_point >= 0x80u) need = 2;
    if (code_point >= 0x800u) need = 3;
    if (code_point >= 0x10000u) need = 4;
    if (destination.data == nullptr || destination.size < need) return 0;

    if (need == 1) {
        destination.data[0] = static_cast<char>(code_point);
    } else if (need == 2) {
        destination.data[0] = static_cast<char>(0xC0u | (code_point >> 6));
        destination.data[1] = static_cast<char>(0x80u | (code_point & 0x3Fu));
    } else if (need == 3) {
        destination.data[0] = static_cast<char>(0xE0u | (code_point >> 12));
        destination.data[1] = static_cast<char>(0x80u | ((code_point >> 6) & 0x3Fu));
        destination.data[2] = static_cast<char>(0x80u | (code_point & 0x3Fu));
    } else {
        destination.data[0] = static_cast<char>(0xF0u | (code_point >> 18));
        destination.data[1] = static_cast<char>(0x80u | ((code_point >> 12) & 0x3Fu));
        destination.data[2] = static_cast<char>(0x80u | ((code_point >> 6) & 0x3Fu));
        destination.data[3] = static_cast<char>(0x80u | (code_point & 0x3Fu));
    }
    return need;
}

[[nodiscard]] constexpr usize encode_utf16(u32 code_point, Slice<char16> destination) noexcept {
    code_point = sanitize_scalar(code_point);
    if (code_point < 0x10000u) {
        if (destination.data == nullptr || destination.size < 1) return 0;
        destination.data[0] = static_cast<char16>(code_point);
        return 1;
    }

    if (destination.data == nullptr || destination.size < 2) return 0;
    const u32 value     = code_point - 0x10000u;
    destination.data[0] = static_cast<char16>(0xD800u + (value >> 10));
    destination.data[1] = static_cast<char16>(0xDC00u + (value & 0x3FFu));
    return 2;
}

// Returns 0 and writes nothing when code_point is not a scalar or the buffer is too small.
[[nodiscard]] constexpr usize try_encode_utf8(u32 code_point, Slice<char> destination) noexcept {
    if (!is_unicode_scalar(code_point)) return 0;
    return encode_utf8(code_point, destination);
}

// Returns 0 and writes nothing when code_point is not a scalar or the buffer is too small.
[[nodiscard]] constexpr usize try_encode_utf16(u32 code_point, Slice<char16> destination) noexcept {
    if (!is_unicode_scalar(code_point)) return 0;
    return encode_utf16(code_point, destination);
}

// `data` is allocated with `allocator` and has a trailing NUL at [size].
// `size` excludes that NUL. Empty input leaves `data` null and does not allocate.
// destroy() frees `data`. A temporary allocator ignores that free; those bytes
// then live until rewind or destroy_temporary_storage.
template <typename Unit>
struct Encoded {
    Unit *data = nullptr;
    usize size = 0;
    Allocator allocator;
};

template <typename Unit>
constexpr void destroy(Encoded<Unit> *text) noexcept {
    NOSTD_ASSERT(text != nullptr);
    any_free_array(text->allocator, text->data);
    *text = {};
}

namespace detail {

template <typename Unit>
[[nodiscard]] constexpr Decoded decode_text(Slice<Unit> text) noexcept {
    if constexpr (sizeof(Unit) == 1) {
        return decode_utf8(text);
    } else if constexpr (sizeof(Unit) == 2) {
        return decode_utf16(text);
    } else {
        static_assert(sizeof(Unit) == 4, "transcode requires a 1, 2, or 4 byte code unit!");
        Decoded decoded{};
        if (is_empty(text)) return decoded;
        decoded.code_point = sanitize_scalar(static_cast<u32>(text.data[0]));
        decoded.size       = 1;
        return decoded;
    }
}

template <typename Unit>
[[nodiscard]] constexpr usize write_encoded(u32 code_point, Unit *destination) noexcept {
    if constexpr (sizeof(Unit) == 1) {
        return encode_utf8(code_point, create_slice(destination, 4));
    } else if constexpr (sizeof(Unit) == 2) {
        return encode_utf16(code_point, create_slice(destination, 2));
    } else {
        static_assert(sizeof(Unit) == 4, "transcode requires a 1, 2, or 4 byte code unit!");
        destination[0] = static_cast<Unit>(sanitize_scalar(code_point));
        return 1;
    }
}

template <typename In, typename Out>
[[nodiscard]] constexpr auto transcode(
        Slice<In> text,
        Allocator allocator) noexcept -> Encoded<Out> {
    Encoded<Out> result{};
    if (is_empty(text)) return result;

    usize units  = 0;
    usize cursor = 0;
    while (cursor < text.size) {
        Slice<In> rest{};
        rest.data             = text.data + cursor;
        rest.size             = text.size - cursor;
        const Decoded decoded = decode_text(rest);
        const usize taken     = decoded.size == 0 ? 1 : decoded.size;
        Out scratch[4]        = {};
        const usize width     = write_encoded(decoded.code_point, scratch);
        NOSTD_ASSERT(width > 0);
        if (!try_add(&units, units, width)) [[unlikely]] {
            NOSTD_PANIC("Allocation failed!");
        }
        cursor += taken;
    }

    usize allocated = 0;
    if (!try_add(&allocated, units, usize{1})) [[unlikely]] {
        NOSTD_PANIC("Allocation failed!");
    }

    Out *buffer = any_allocate_array<Out>(allocator, allocated);
    if (buffer == nullptr) [[unlikely]] {
        NOSTD_PANIC("Allocation failed!");
    }

    usize written = 0;
    cursor        = 0;
    while (cursor < text.size) {
        Slice<In> rest{};
        rest.data             = text.data + cursor;
        rest.size             = text.size - cursor;
        const Decoded decoded = decode_text(rest);
        const usize taken     = decoded.size == 0 ? 1 : decoded.size;
        const usize width     = write_encoded(decoded.code_point, buffer + written);
        NOSTD_ASSERT(width > 0);
        written += width;
        cursor += taken;
    }

    buffer[written] = 0;

    result.data      = buffer;
    result.size      = written;
    result.allocator = allocator;
    return result;
}

} // namespace detail

template <typename Unit>
[[nodiscard]] constexpr auto utf8_to_utf16(
        Slice<Unit> text,
        Allocator allocator = get_allocator()) noexcept -> Encoded<char16> {
    static_assert(sizeof(Unit) == 1, "utf8_to_utf16 requires a 1-byte code unit!");
    return detail::transcode<Unit, char16>(text, allocator);
}

template <typename Unit>
[[nodiscard]] constexpr auto utf16_to_utf8(
        Slice<Unit> text,
        Allocator allocator = get_allocator()) noexcept -> Encoded<char> {
    static_assert(sizeof(Unit) == 2, "utf16_to_utf8 requires a 2-byte code unit!");
    return detail::transcode<Unit, char>(text, allocator);
}

template <typename Unit>
[[nodiscard]] constexpr auto utf8_to_utf32(
        Slice<Unit> text,
        Allocator allocator = get_allocator()) noexcept -> Encoded<char32> {
    static_assert(sizeof(Unit) == 1, "utf8_to_utf32 requires a 1-byte code unit!");
    return detail::transcode<Unit, char32>(text, allocator);
}

template <typename Unit>
[[nodiscard]] constexpr Encoded<char> utf32_to_utf8(
        Slice<Unit> text,
        Allocator allocator = get_allocator()) noexcept {
    static_assert(sizeof(Unit) == 4, "utf32_to_utf8 requires a 4-byte code unit!");
    return detail::transcode<Unit, char>(text, allocator);
}

template <typename Unit>
[[nodiscard]] constexpr auto utf16_to_utf32(
        Slice<Unit> text,
        Allocator allocator = get_allocator()) noexcept -> Encoded<char32> {
    static_assert(sizeof(Unit) == 2, "utf16_to_utf32 requires a 2-byte code unit!");
    return detail::transcode<Unit, char32>(text, allocator);
}

template <typename Unit>
[[nodiscard]] constexpr auto utf32_to_utf16(
        Slice<Unit> text,
        Allocator allocator = get_allocator()) noexcept -> Encoded<char16> {
    static_assert(sizeof(Unit) == 4, "utf32_to_utf16 requires a 4-byte code unit!");
    return detail::transcode<Unit, char16>(text, allocator);
}

// Simple case mapping: one code point to one code point. Unmapped characters
// stay unchanged. This is not full Unicode case expansion (ß stays ß).
struct Case_Span {
    u32 first  = 0;
    u32 last   = 0;
    u32 stride = 1;
    s32 delta  = 0;
};

#include <nostd/detail/unicode_case.hpp>

namespace detail {

[[nodiscard]] constexpr u32 map_simple_case(u32 code_point, Slice<const Case_Span> spans) noexcept {
    usize lo = 0;
    usize hi = spans.size;
    while (lo < hi) {
        const usize mid = lo + (hi - lo) / 2;
        if (spans[mid].first <= code_point) lo = mid + 1;
        else hi = mid;
    }
    if (lo == 0) return code_point;
    const Case_Span span = spans[lo - 1];
    if (code_point > span.last) return code_point;
    if (((code_point - span.first) % span.stride) != 0) return code_point;
    return static_cast<u32>(static_cast<s32>(code_point) + span.delta);
}

} // namespace detail

[[nodiscard]] constexpr u32 to_lower(u32 code_point) noexcept {
    if (code_point < 0x80u) [[likely]] {
        if (code_point >= static_cast<u32>('A') && code_point <= static_cast<u32>('Z')) return code_point + 32u;
        return code_point;
    }
    return detail::map_simple_case(code_point, {.data = LOWER_SPANS, .size = LOWER_SPANS_SIZE});
}

[[nodiscard]] constexpr u32 to_upper(u32 code_point) noexcept {
    if (code_point < 0x80u) [[likely]] {
        if (code_point >= static_cast<u32>('a') && code_point <= static_cast<u32>('z')) return code_point - 32u;
        return code_point;
    }
    return detail::map_simple_case(code_point, {.data = UPPER_SPANS, .size = UPPER_SPANS_SIZE});
}

struct Utf8_Converted {
    usize written  = 0;
    usize consumed = 0;
};

// A destination with a null pointer reports the size needed in written and consumes the whole input.
template <typename Unit>
[[nodiscard]] constexpr Utf8_Converted utf8_to_lower(Slice<Unit> text, Slice<char> destination) noexcept {
    static_assert(sizeof(Unit) == 1, "utf8_to_lower requires a 1-byte code unit!");

    Utf8_Converted result{};
    if (is_empty(text)) return result;

    const bool dry_run = destination.data == nullptr;
    usize cursor       = 0;
    while (cursor < text.size) {
        Slice<Unit> rest{};
        rest.data = text.data + cursor;
        rest.size = text.size - cursor;
        const Decoded decoded = decode_utf8(rest);
        if (decoded.size == 0) break;

        char encoded[4];
        const usize count = encode_utf8(to_lower(decoded.code_point), {.data = encoded, .size = 4});
        if (count == 0) break;
        if (!dry_run && count > destination.size - result.written) break;
        if (!dry_run) {
            copy(destination.data + result.written, encoded, count);
        }
        result.written += count;
        cursor += decoded.size;
        result.consumed = cursor;
    }
    return result;
}

template <typename Unit>
[[nodiscard]] constexpr Decoded next_code_point(Slice<Unit> text) noexcept {
    static_assert(
            sizeof(Unit) == 1 || sizeof(Unit) == 2 || sizeof(Unit) == 4,
            "next_code_point requires a 1, 2, or 4 byte code unit!");
    if (is_empty(text)) return {};

    if constexpr (sizeof(Unit) == 1) {
        return decode_utf8(text);
    } else if constexpr (sizeof(Unit) == 2) {
        return decode_utf16(text);
    } else {
        const u32 code_point = sanitize_scalar(static_cast<u32>(text.data[0]));
        return {.code_point = code_point, .size = 1};
    }
}

template <typename Unit>
[[nodiscard]] constexpr Decoded previous_code_point(Slice<Unit> text) noexcept {
    static_assert(
            sizeof(Unit) == 1 || sizeof(Unit) == 2 || sizeof(Unit) == 4,
            "previous_code_point requires a 1, 2, or 4 byte code unit!");
    if (is_empty(text)) return {};

    if constexpr (sizeof(Unit) == 1) {
        usize start       = text.size - 1;
        const usize limit = text.size > 4 ? text.size - 4 : 0;
        while (start > limit && (static_cast<u8>(text.data[start]) & 0xC0u) == 0x80u) {
            start -= 1;
        }
        Slice<Unit> window{};
        window.data = text.data + start;
        window.size = text.size - start;
        const Decoded decoded = decode_utf8(window);
        if (decoded.size == window.size) return decoded;
        return {.code_point = UNICODE_REPLACEMENT, .size = 1};
    } else if constexpr (sizeof(Unit) == 2) {
        const u32 last = static_cast<u32>(text.data[text.size - 1]);
        if (text.size >= 2 && last >= 0xDC00u && last <= 0xDFFFu) {
            const u32 high = static_cast<u32>(text.data[text.size - 2]);
            if (high >= 0xD800u && high <= 0xDBFFu) {
                Slice<Unit> pair{};
                pair.data = text.data + text.size - 2;
                pair.size = 2;
                return decode_utf16(pair);
            }
        }
        Slice<Unit> tail{};
        tail.data = text.data + text.size - 1;
        tail.size = 1;
        return decode_utf16(tail);
    } else {
        const u32 code_point = sanitize_scalar(static_cast<u32>(text.data[text.size - 1]));
        return {.code_point = code_point, .size = 1};
    }
}

} // namespace nostd
