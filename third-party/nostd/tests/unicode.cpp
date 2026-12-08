#include <nostd/unicode.hpp>

#include <nostd/types.hpp>
#include <nostd/slice.hpp>

#include "check.hpp"

#include <stdio.h>

using namespace nostd;

template <typename T>
[[nodiscard]] constexpr auto bytes(T *data, usize size) noexcept -> Slice<T> {
    return {.data = data, .size = size};
}

namespace {

constexpr usize ITERATION_LIMIT = 64;

bool code_points_match(
        const u32 *forward,
        usize forward_count,
        const u32 *backward,
        usize backward_count) noexcept {
    if (forward_count != backward_count) return false;
    for (usize index = 0; index < forward_count; index += 1) {
        if (forward[index] != backward[forward_count - 1 - index]) return false;
    }
    return true;
}

bool utf8_iteration_matches(const char *data, usize size) noexcept {
    u32 forward[ITERATION_LIMIT];
    u32 backward[ITERATION_LIMIT];
    usize forward_count = 0;
    usize cursor        = 0;
    while (cursor < size) {
        const Decoded decoded = next_code_point(bytes(data + cursor, size - cursor));
        if (decoded.size == 0 || decoded.size > size - cursor || forward_count == ITERATION_LIMIT) return false;
        forward[forward_count] = decoded.code_point;
        forward_count += 1;
        cursor += decoded.size;
    }

    usize backward_count = 0;
    usize end            = size;
    while (end > 0) {
        const Decoded decoded = previous_code_point(bytes(data, end));
        if (decoded.size == 0 || decoded.size > end || backward_count == ITERATION_LIMIT) return false;
        backward[backward_count] = decoded.code_point;
        backward_count += 1;
        end -= decoded.size;
    }
    return code_points_match(forward, forward_count, backward, backward_count);
}

bool utf16_iteration_matches(const char16 *data, usize size) noexcept {
    u32 forward[ITERATION_LIMIT];
    u32 backward[ITERATION_LIMIT];
    usize forward_count = 0;
    usize cursor        = 0;
    while (cursor < size) {
        const Decoded decoded = next_code_point(bytes(data + cursor, size - cursor));
        if (decoded.size == 0 || decoded.size > size - cursor || forward_count == ITERATION_LIMIT) return false;
        forward[forward_count] = decoded.code_point;
        forward_count += 1;
        cursor += decoded.size;
    }

    usize backward_count = 0;
    usize end            = size;
    while (end > 0) {
        const Decoded decoded = previous_code_point(bytes(data, end));
        if (decoded.size == 0 || decoded.size > end || backward_count == ITERATION_LIMIT) return false;
        backward[backward_count] = decoded.code_point;
        backward_count += 1;
        end -= decoded.size;
    }
    return code_points_match(forward, forward_count, backward, backward_count);
}

void check_utf8_sequence(const char *data, usize size, const u32 *expected, usize expected_count) noexcept {
    usize cursor = 0;
    for (usize index = 0; index < expected_count; index += 1) {
        CHECK(cursor < size);
        const Decoded decoded = decode_utf8(bytes(data + cursor, size - cursor));
        CHECK(decoded.code_point == expected[index]);
        CHECK(decoded.size >= 1);
        CHECK(decoded.size <= size - cursor);
        cursor += decoded.size;
    }
    CHECK(cursor == size);
}

bool every_short_utf8_iteration_matches() noexcept {
    for (u32 first = 0; first < 256; first += 1) {
        const char one[] = {static_cast<char>(first)};
        if (!utf8_iteration_matches(one, 1)) {
            fprintf(stderr, "utf8 iteration mismatch: %02X\n", first);
            return false;
        }
        for (u32 second = 0; second < 256; second += 1) {
            const char two[] = {static_cast<char>(first), static_cast<char>(second)};
            if (!utf8_iteration_matches(two, 2)) {
                fprintf(stderr, "utf8 iteration mismatch: %02X %02X\n", first, second);
                return false;
            }
            for (u32 third = 0; third < 256; third += 1) {
                const char three[] = {
                        static_cast<char>(first),
                        static_cast<char>(second),
                        static_cast<char>(third),
                };
                if (!utf8_iteration_matches(three, 3)) {
                    fprintf(stderr, "utf8 iteration mismatch: %02X %02X %02X\n", first, second, third);
                    return false;
                }
            }
        }
    }
    return true;
}

bool scalars_round_trip() noexcept {
    char utf8[4];
    char16 utf16[2];
    for (u32 code_point = 0; code_point <= UNICODE_MAX; code_point += 1) {
        if (!is_unicode_scalar(code_point)) {
            if (try_encode_utf8(code_point, bytes(utf8, 4)) != 0 || try_encode_utf16(code_point, bytes(utf16, 2)) != 0) {
                fprintf(stderr, "try_encode accepted non-scalar U+%04X\n", code_point);
                return false;
            }
            const usize utf8_count = encode_utf8(code_point, bytes(utf8, 4));
            const Decoded decoded  = decode_utf8(bytes(utf8, utf8_count));
            if (utf8_count != 3 || decoded.code_point != UNICODE_REPLACEMENT || decoded.size != 3) {
                fprintf(stderr, "utf8 replacement failed for U+%04X\n", code_point);
                return false;
            }
            const usize utf16_count = encode_utf16(code_point, bytes(utf16, 2));
            const Decoded wide      = decode_utf16(bytes(utf16, utf16_count));
            if (utf16_count != 1 || wide.code_point != UNICODE_REPLACEMENT || wide.size != 1) {
                fprintf(stderr, "utf16 replacement failed for U+%04X\n", code_point);
                return false;
            }
            continue;
        }

        const usize utf8_count = encode_utf8(code_point, bytes(utf8, 4));
        if (try_encode_utf8(code_point, bytes(utf8, 4)) != utf8_count) {
            fprintf(stderr, "try_encode_utf8 mismatch U+%04X\n", code_point);
            return false;
        }
        const Decoded decoded = decode_utf8(bytes(utf8, utf8_count));
        if (decoded.code_point != code_point || decoded.size != utf8_count) {
            fprintf(stderr, "utf8 round trip failed: U+%04X\n", code_point);
            return false;
        }

        const usize utf16_count = encode_utf16(code_point, bytes(utf16, 2));
        if (try_encode_utf16(code_point, bytes(utf16, 2)) != utf16_count) {
            fprintf(stderr, "try_encode_utf16 mismatch U+%04X\n", code_point);
            return false;
        }
        const Decoded wide = decode_utf16(bytes(utf16, utf16_count));
        if (wide.code_point != code_point || wide.size != utf16_count) {
            fprintf(stderr, "utf16 round trip failed: U+%04X\n", code_point);
            return false;
        }
    }
    return true;
}

} // namespace

[[nodiscard]] constexpr bool same_bytes(const char *left, const char *right, usize size) noexcept {
    for (usize index = 0; index < size; index += 1) {
        if (left[index] != right[index]) return false;
    }
    return true;
}

[[nodiscard]] constexpr bool encoding_round_trip() noexcept {
    Encoded<char16> empty = utf8_to_utf16(Slice<const char>{});
    if (empty.data != nullptr || empty.size != 0) return false;
    destroy(&empty);

    const char ascii[] = {'A', 'b'};
    Encoded<char16> wide = utf8_to_utf16(bytes(ascii, 2));
    if (wide.data == nullptr || wide.size != 2 || wide.data[2] != 0) return false;
    if (wide.data[0] != u'A' || wide.data[1] != u'b') return false;
    Encoded<char> back = utf16_to_utf8(bytes(wide.data, wide.size));
    if (back.data == nullptr || back.size != 2 || back.data[2] != 0) return false;
    if (back.data[0] != 'A' || back.data[1] != 'b') return false;

    const char file[] = {
            '\xD1', '\x84', '\xD0', '\xB0', '\xD0', '\xB9', '\xD0', '\xBB',
    };
    Encoded<char16> cyr = utf8_to_utf16(bytes(file, 8));
    if (cyr.data == nullptr || cyr.size != 4 || cyr.data[4] != 0) return false;
    if (cyr.data[0] != 0x0444 || cyr.data[1] != 0x0430) return false;
    if (cyr.data[2] != 0x0439 || cyr.data[3] != 0x043B) return false;
    Encoded<char> cyr_back = utf16_to_utf8(bytes(cyr.data, cyr.size));
    if (cyr_back.data == nullptr || cyr_back.size != 8 || cyr_back.data[8] != 0) return false;
    if (!same_bytes(cyr_back.data, file, 8)) return false;

    const char grin[] = {'\xF0', '\x9F', '\x98', '\x80'};
    Encoded<char16> emoji = utf8_to_utf16(bytes(grin, 4));
    if (emoji.data == nullptr || emoji.size != 2 || emoji.data[2] != 0) return false;
    if (emoji.data[0] != 0xD83D || emoji.data[1] != 0xDE00) return false;

    Encoded<char32> utf32 = utf16_to_utf32(bytes(emoji.data, emoji.size));
    if (utf32.data == nullptr || utf32.size != 1 || utf32.data[1] != 0) return false;
    if (utf32.data[0] != 0x1F600u) return false;
    Encoded<char> grin_back = utf32_to_utf8(bytes(utf32.data, utf32.size));
    if (grin_back.data == nullptr || grin_back.size != 4 || grin_back.data[4] != 0) return false;
    if (!same_bytes(grin_back.data, grin, 4)) return false;
    Encoded<char16> pair = utf32_to_utf16(bytes(utf32.data, utf32.size));
    if (pair.data == nullptr || pair.size != 2 || pair.data[2] != 0) return false;
    if (pair.data[0] != 0xD83D || pair.data[1] != 0xDE00) return false;
    Encoded<char32> from_utf8 = utf8_to_utf32(bytes(grin, 4));
    if (from_utf8.data == nullptr || from_utf8.size != 1 || from_utf8.data[0] != 0x1F600u) return false;

    const char bad[] = {'\xFF'};
    Encoded<char16> replaced = utf8_to_utf16(bytes(bad, 1));
    if (replaced.data == nullptr || replaced.size != 1 || replaced.data[1] != 0) return false;
    if (replaced.data[0] != static_cast<char16>(UNICODE_REPLACEMENT)) return false;
    Encoded<char> replaced_utf8 = utf16_to_utf8(bytes(replaced.data, replaced.size));
    if (replaced_utf8.data == nullptr || replaced_utf8.size != 3 || replaced_utf8.data[3] != 0) return false;
    if (replaced_utf8.data[0] != '\xEF' || replaced_utf8.data[1] != '\xBF' || replaced_utf8.data[2] != '\xBD') {
        return false;
    }

    destroy(&wide);
    destroy(&back);
    destroy(&cyr);
    destroy(&cyr_back);
    destroy(&emoji);
    destroy(&utf32);
    destroy(&grin_back);
    destroy(&pair);
    destroy(&from_utf8);
    destroy(&replaced);
    destroy(&replaced_utf8);
    return wide.data == nullptr && replaced_utf8.data == nullptr;
}

static_assert(encoding_round_trip());

void test_unicode() {
    CHECK(encoding_round_trip());
    CHECK(decode_utf8(bytes("A", 1)).code_point == 'A');
    CHECK(decode_utf8(bytes("A", 1)).size == 1);
    CHECK(decode_utf8(Slice<const char>{}).size == 0);
    CHECK(previous_code_point(Slice<const char>{}).size == 0);

    constexpr char acute[] = {'\xC3', '\xA9'};
    const Decoded two      = decode_utf8(bytes(acute, 2));
    CHECK(two.code_point == 0x00E9u && two.size == 2);

    constexpr char euro[] = {'\xE2', '\x82', '\xAC'};
    const Decoded three  = decode_utf8(bytes(euro, 3));
    CHECK(three.code_point == 0x20ACu && three.size == 3);

    constexpr char emoji[] = {'\xF0', '\x9F', '\x98', '\x80'};
    const Decoded four     = decode_utf8(bytes(emoji, 4));
    CHECK(four.code_point == 0x1F600u && four.size == 4);

    char encoded[4];
    CHECK(encode_utf8(0x1F600u, bytes(encoded, 4)) == 4);
    CHECK(decode_utf8(bytes(encoded, 4)).code_point == 0x1F600u);

    constexpr char broken[] = {'\xFF'};
    CHECK(decode_utf8(bytes(broken, 1)).code_point == UNICODE_REPLACEMENT);
    CHECK(decode_utf8(bytes(broken, 1)).size == 1);

    constexpr char truncated[] = {'\xC3'};
    CHECK(decode_utf8(bytes(truncated, 1)).code_point == UNICODE_REPLACEMENT);
    CHECK(decode_utf8(bytes(truncated, 1)).size == 1);

    constexpr char overlong[] = {'\xE0', '\x80', '\x80'};
    const u32 three_replaced[] = {UNICODE_REPLACEMENT, UNICODE_REPLACEMENT, UNICODE_REPLACEMENT};
    CHECK(decode_utf8(bytes(overlong, 3)).size == 1);
    check_utf8_sequence(overlong, 3, three_replaced, 3);

    constexpr char surrogate[] = {'\xED', '\xA0', '\x80'};
    CHECK(decode_utf8(bytes(surrogate, 3)).size == 1);
    check_utf8_sequence(surrogate, 3, three_replaced, 3);

    constexpr char overlong_four[] = {'\xF0', '\x80', '\x80', '\x80'};
    const u32 four_replaced[] = {
            UNICODE_REPLACEMENT,
            UNICODE_REPLACEMENT,
            UNICODE_REPLACEMENT,
            UNICODE_REPLACEMENT,
    };
    CHECK(decode_utf8(bytes(overlong_four, 4)).size == 1);
    check_utf8_sequence(overlong_four, 4, four_replaced, 4);

    constexpr char too_large[] = {'\xF4', '\x90', '\x80', '\x80'};
    CHECK(decode_utf8(bytes(too_large, 4)).size == 1);
    check_utf8_sequence(too_large, 4, four_replaced, 4);

    constexpr char max_scalar[] = {'\xF4', '\x8F', '\xBF', '\xBF'};
    CHECK(decode_utf8(bytes(max_scalar, 4)).code_point == UNICODE_MAX);
    CHECK(decode_utf8(bytes(max_scalar, 4)).size == 4);

    constexpr char overlong_two[] = {'\xC0', '\x80'};
    const u32 two_replaced[] = {UNICODE_REPLACEMENT, UNICODE_REPLACEMENT};
    CHECK(decode_utf8(bytes(overlong_two, 2)).size == 1);
    check_utf8_sequence(overlong_two, 2, two_replaced, 2);

    constexpr char bad_euro[] = {'\xE2', '\x82', '\x41'};
    const u32 replacement_then_a[] = {UNICODE_REPLACEMENT, static_cast<u32>('A')};
    CHECK(decode_utf8(bytes(bad_euro, 3)).code_point == UNICODE_REPLACEMENT);
    CHECK(decode_utf8(bytes(bad_euro, 3)).size == 2);
    check_utf8_sequence(bad_euro, 3, replacement_then_a, 2);

    constexpr char short_euro[] = {'\xE2', '\x82'};
    CHECK(decode_utf8(bytes(short_euro, 2)).code_point == UNICODE_REPLACEMENT);
    CHECK(decode_utf8(bytes(short_euro, 2)).size == 2);

    constexpr char short_emoji[] = {'\xF0', '\x9F', '\x98'};
    CHECK(decode_utf8(bytes(short_emoji, 3)).code_point == UNICODE_REPLACEMENT);
    CHECK(decode_utf8(bytes(short_emoji, 3)).size == 3);

    constexpr char continuation[] = {'\x80'};
    CHECK(decode_utf8(bytes(continuation, 1)).code_point == UNICODE_REPLACEMENT);
    CHECK(decode_utf8(bytes(continuation, 1)).size == 1);

    constexpr char stray[] = {'a', '\x80', '\x80'};
    const Decoded stray_back = previous_code_point(bytes(stray, 3));
    CHECK(stray_back.code_point == UNICODE_REPLACEMENT);
    CHECK(stray_back.size == 1);
    CHECK(utf8_iteration_matches(stray, 3));

    constexpr char acute_stray[] = {'\xC3', '\xA9', '\xA9'};
    const Decoded acute_back     = previous_code_point(bytes(acute_stray, 3));
    CHECK(acute_back.code_point == UNICODE_REPLACEMENT);
    CHECK(acute_back.size == 1);
    const Decoded acute_unit = previous_code_point(bytes(acute_stray, 2));
    CHECK(acute_unit.code_point == 0x00E9u && acute_unit.size == 2);

    char continuations[32];
    for (usize index = 0; index < 32; index += 1) {
        continuations[index] = static_cast<char>(0x80);
    }
    usize end      = 32;
    bool one_byte  = true;
    for (usize step = 0; step < 32; step += 1) {
        const Decoded decoded = previous_code_point(bytes(continuations, end));
        if (decoded.code_point != UNICODE_REPLACEMENT || decoded.size != 1) one_byte = false;
        end -= decoded.size == 0 ? 1 : decoded.size;
    }
    CHECK(one_byte);
    CHECK(end == 0);
    CHECK(utf8_iteration_matches(continuations, 32));

    constexpr char mixed[] = {
            'A',
            '\xC3', '\xA9',
            '\xE2', '\x82', '\xAC',
            '\xF0', '\x9F', '\x98', '\x80',
            '\x80',
            '\xE0', '\x80', '\x80',
            '\xE2', '\x82', '\x41',
            '\xF4', '\x8F', '\xBF', '\xBF',
            '\xF0', '\x80', '\x80', '\x80',
    };
    CHECK(utf8_iteration_matches(mixed, sizeof(mixed)));
    CHECK(utf8_iteration_matches(overlong, 3));
    CHECK(utf8_iteration_matches(bad_euro, 3));
    CHECK(utf8_iteration_matches(short_euro, 2));
    CHECK(utf8_iteration_matches(short_emoji, 3));
    CHECK(utf8_iteration_matches(max_scalar, 4));

    char16 wide[2];
    CHECK(encode_utf16(0x1F600u, bytes(wide, 2)) == 2);
    const Decoded decoded = decode_utf16(bytes(wide, 2));
    CHECK(decoded.code_point == 0x1F600u && decoded.size == 2);
    const Decoded wide_back = previous_code_point(bytes(wide, 2));
    CHECK(wide_back.code_point == 0x1F600u && wide_back.size == 2);
    CHECK(utf16_iteration_matches(wide, 2));

    const char16 lone_high[] = {static_cast<char16>(0xD800)};
    const char16 lone_low[]  = {static_cast<char16>(0xDC00)};
    const char16 two_high[]  = {static_cast<char16>(0xD800), static_cast<char16>(0xD800)};
    const char16 pair_then_low[] = {
            static_cast<char16>(0xD83D),
            static_cast<char16>(0xDE00),
            static_cast<char16>(0xDC00),
    };
    CHECK(utf16_iteration_matches(lone_high, 1));
    CHECK(utf16_iteration_matches(lone_low, 1));
    CHECK(utf16_iteration_matches(two_high, 2));
    CHECK(utf16_iteration_matches(pair_then_low, 3));
    CHECK(previous_code_point(bytes(lone_low, 1)).code_point == UNICODE_REPLACEMENT);
    CHECK(previous_code_point(bytes(lone_low, 1)).size == 1);
    CHECK(next_code_point(bytes(lone_high, 1)).size == 1);

    char untouched[4] = {1, 2, 3, 4};
    CHECK(try_encode_utf8(0xD800u, bytes(untouched, 4)) == 0);
    CHECK(try_encode_utf8(0x110000u, bytes(untouched, 4)) == 0);
    CHECK(untouched[0] == 1 && untouched[1] == 2 && untouched[2] == 3 && untouched[3] == 4);
    CHECK(encode_utf8(0xD800u, bytes(untouched, 4)) == 3);
    CHECK(decode_utf8(bytes(untouched, 3)).code_point == UNICODE_REPLACEMENT);

    char16 wide_untouched[2] = {1, 2};
    CHECK(try_encode_utf16(0xDFFFu, bytes(wide_untouched, 2)) == 0);
    CHECK(try_encode_utf16(0x110000u, bytes(wide_untouched, 2)) == 0);
    CHECK(wide_untouched[0] == 1 && wide_untouched[1] == 2);

    CHECK(to_lower(u32{0x00C9}) == 0x00E9u);
    CHECK(to_upper(u32{0x00E9}) == 0x00C9u);
    CHECK(to_lower(u32{0x0130}) == u32{'i'});
    CHECK(to_lower(0x0401u) == 0x0451u);
    CHECK(to_upper(0x0451u) == 0x0401u);
    CHECK(to_lower(0x0386u) == 0x03ACu);
    CHECK(to_lower(0x1EA0u) == 0x1EA1u);
    CHECK(to_lower(0x0531u) == 0x0561u);
    CHECK(to_lower(0x0460u) == 0x0461u);
    CHECK(to_upper(0x0131u) == 0x0049u);
    CHECK(to_upper(0x017Fu) == 0x0053u);
    CHECK(to_upper(0x03C2u) == 0x03A3u);
    CHECK(to_upper(0x03D0u) == 0x0392u);
    CHECK(to_upper(0x03D1u) == 0x0398u);
    CHECK(to_upper(0x03D5u) == 0x03A6u);
    CHECK(to_upper(0x03D6u) == 0x03A0u);
    CHECK(to_lower(0x212Au) == 0x006Bu);
    CHECK(to_lower(0x2126u) == 0x03C9u);
    CHECK(to_lower(0x212Bu) == 0x00E5u);
    CHECK(to_lower(0x0178u) == 0x00FFu);
    CHECK(to_upper(0x00FFu) == 0x0178u);
    CHECK(to_upper(0x00B5u) == 0x039Cu);
    CHECK(to_lower(0x00DFu) == 0x00DFu);
    CHECK(to_upper(0x00DFu) == 0x00DFu);
    CHECK(to_lower(0x03A3u) == 0x03C3u);
    CHECK(to_lower(0x023Au) == 0x2C65u);

    constexpr char dotted[] = {'\xC4', '\xB0'};
    char lowered[4]         = {};
    const Utf8_Converted dotted_lower = utf8_to_lower(bytes(dotted, 2), bytes(lowered, 4));
    CHECK(dotted_lower.written == 1);
    CHECK(dotted_lower.consumed == 2);
    CHECK(lowered[0] == 'i');

    const Utf8_Converted dry = utf8_to_lower(bytes(dotted, 2), {});
    CHECK(dry.written == 1);
    CHECK(dry.consumed == 2);

    const Utf8_Converted empty = utf8_to_lower(Slice<const char>{}, {});
    CHECK(empty.written == 0 && empty.consumed == 0);

    char tiny[1] = {};
    const Utf8_Converted short_ascii = utf8_to_lower(bytes("Ab", 2), bytes(tiny, 1));
    CHECK(short_ascii.written == 1);
    CHECK(short_ascii.consumed == 1);
    CHECK(tiny[0] == 'a');

    constexpr char stroke[] = {'\xC8', '\xBA'};
    char stroke_lower[4]    = {};
    const Utf8_Converted grown = utf8_to_lower(bytes(stroke, 2), bytes(stroke_lower, 4));
    CHECK(grown.written == 3);
    CHECK(grown.consumed == 2);
    CHECK(stroke_lower[0] == '\xE2' && stroke_lower[1] == '\xB1' && stroke_lower[2] == '\xA5');

    char stroke_small[2] = {'x', 'y'};
    const Utf8_Converted clipped = utf8_to_lower(bytes(stroke, 2), bytes(stroke_small, 2));
    CHECK(clipped.written == 0);
    CHECK(clipped.consumed == 0);
    CHECK(stroke_small[0] == 'x' && stroke_small[1] == 'y');

    const Utf8_Converted stroke_dry = utf8_to_lower(bytes(stroke, 2), {});
    CHECK(stroke_dry.written == 3);
    CHECK(stroke_dry.consumed == 2);

    constexpr char bad_byte[] = {'\xFF'};
    char bad_dest[3]          = {};
    const Utf8_Converted bad_short = utf8_to_lower(bytes(bad_byte, 1), bytes(bad_dest, 2));
    CHECK(bad_short.written == 0);
    CHECK(bad_short.consumed == 0);
    const Utf8_Converted bad_dry = utf8_to_lower(bytes(bad_byte, 1), {});
    CHECK(bad_dry.written == 3);
    CHECK(bad_dry.consumed == 1);

    CHECK(every_short_utf8_iteration_matches());
    CHECK(scalars_round_trip());
}
