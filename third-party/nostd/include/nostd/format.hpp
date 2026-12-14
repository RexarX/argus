#pragma once

#include <nostd/assert.hpp>
#include <nostd/bit.hpp>
#include <nostd/detail/diagnostic_format.hpp>
#include <nostd/detail/format_string.hpp>
#include <nostd/floats.hpp>
#include <nostd/mem/common.hpp>
#include <nostd/meta.hpp>
#include <nostd/types.hpp>

namespace nostd {

// Stack storage for format() when the caller does not pass a capacity, including
// the trailing NUL. A longer result is allocated from the default allocator.
// format<Capacity>() stores into that array and truncates when it fills.
// tformat() does not use this array. Its buffer comes from temporary storage.
constexpr usize FORMAT_TEXT_CAPACITY = 512;

// Smallest block tformat() takes from temporary storage, including the trailing NUL.
// A longer result allocates the size it needs.
constexpr usize FORMAT_TEMPORARY_CAPACITY = 64;

// Precision 255 means 6 digits. 0 means no fractional digits.
// Values above 15 are clamped.
// Shortest printing is Float_Notation::SHORTEST.
inline constexpr u8 FLOAT_PRECISION_DEFAULT = 255;

// Do not cache data across append. overflow may replace it.
// The buffer does not own memory. capacity counts a trailing NUL slot:
// at most capacity - 1 characters are stored when capacity > 0.
// format_to on Format_Text never allocates. Assert and panic depend on that.
// format() may point `allocated` at default-allocator storage when `data` fills.
template <Is_Character Char>
struct Basic_Format_Buffer {
    Char *data         = nullptr;
    usize size         = 0;
    usize capacity     = 0;
    usize dropped      = 0;
    Format_Error error = Format_Error::NONE;
    // Called when a write needs room. May flush (set size = 0), grow (replace
    // data and capacity), or do neither and return false.
    using Overflow_Callback = bool (*)(void *user, Basic_Format_Buffer<Char> *buffer, usize needed) noexcept;
    Overflow_Callback overflow = nullptr;
    void *user                 = nullptr;
};

template <Is_Character Char, usize Capacity>
struct Basic_Format_Text {
    static_assert(Capacity > 0, "Format_Text capacity must be greater than 0!");

    Char data[Capacity] = {};
    usize size          = 0;
    usize dropped       = 0;
    Format_Error error  = Format_Error::NONE;
    // Set when format() outgrows `data`. The full text is `allocated` for `size`
    // units, including a trailing NUL at [size]. It comes from the default
    // allocator. destroy() frees it. `data` is then a stale prefix.
    Char *allocated = nullptr;
};

// Result of tformat(). `data` includes a trailing NUL at [size] and stays in
// temporary storage until rewind or destroy_temporary_storage. tformat() does not free it.
template <Is_Character Char>
struct Basic_Temporary_Format {
    Char *data         = nullptr;
    usize size         = 0;
    usize dropped      = 0;
    Format_Error error = Format_Error::NONE;
};

template <usize Capacity>
using Format_Text = Basic_Format_Text<char, Capacity>;

using Temporary_Format = Basic_Temporary_Format<char>;

enum class Int_Base : u8 {
    DECIMAL,
    BINARY,
    OCT,
    HEX,
};

enum class Float_Notation : u8 {
    GENERAL,
    FIXED,
    SCIENTIFIC,
    SHORTEST,
};

enum class Format_Align : u8 {
    LEFT,
    RIGHT,
    CENTER,
};

struct Integer_Spec {
    Int_Base base = Int_Base::DECIMAL;
    u8 min_digits = 0;
    bool upper    = false;
    bool prefix   = false;
    bool plus     = false;
};

// Exponent text is "1e+5", not "1e+05". -0 keeps its sign. nan does not. inf does.
// FIXED below 2^64 is exact and rounds ties to even. SCIENTIFIC estimates the
// exponent, scales once, and corrects by a step or two.
struct Float_Spec {
    Float_Notation notation = Float_Notation::GENERAL;
    u8 precision            = FLOAT_PRECISION_DEFAULT;
    bool keep_zeros         = false;
    bool plus               = false;
};

template <Is_Integer T>
struct Formatted_Integer {
    T value = {};
    Integer_Spec spec;
};

template <Is_Floating T>
struct Formatted_Float {
    T value = {};
    Float_Spec spec;
};

// width counts code units, not display columns or code points. fill 0 means a space.
template <typename T>
struct Formatted_Aligned {
    T value            = {};
    usize width        = 0;
    Format_Align align = Format_Align::LEFT;
    char fill          = 0;
};

template <typename Char>
constexpr void terminate(Basic_Format_Buffer<Char> *buffer) noexcept {
    if (buffer->data != nullptr && buffer->size < buffer->capacity) {
        buffer->data[buffer->size] = Char{};
    }
}

template <typename Char>
constexpr void init(Basic_Format_Buffer<Char> *buffer, Char *storage, usize capacity) noexcept {
    NOSTD_ASSERT(buffer != nullptr);

    buffer->data       = storage;
    buffer->size       = 0;
    buffer->capacity   = storage == nullptr ? 0 : capacity;
    buffer->dropped    = 0;
    buffer->error      = Format_Error::NONE;
    buffer->overflow   = nullptr;
    buffer->user       = nullptr;
    terminate(buffer);
}

template <typename Char>
constexpr void clear(Basic_Format_Buffer<Char> *buffer) noexcept {
    NOSTD_ASSERT(buffer != nullptr);

    buffer->size    = 0;
    buffer->dropped = 0;
    buffer->error   = Format_Error::NONE;
    terminate(buffer);
}

namespace detail {

template <typename Char>
[[nodiscard]] constexpr usize writable_room(const Basic_Format_Buffer<Char> &buffer) noexcept {
    if (buffer.data == nullptr || buffer.capacity <= buffer.size + 1) return 0;
    return buffer.capacity - buffer.size - 1;
}

template <typename Char>
[[nodiscard]] constexpr bool make_room(Basic_Format_Buffer<Char> *buffer, usize count) noexcept {
    if (buffer->overflow == nullptr) return false;
    const bool accepted = buffer->overflow(buffer->user, buffer, buffer->size + count + 1);
    if (!accepted) {
        if (buffer->error == Format_Error::NONE) buffer->error = Format_Error::WRITE_FAILED;
        buffer->overflow = nullptr;
        return false;
    }
    return writable_room(*buffer) > 0;
}

} // namespace detail

// Both the single-unit and bulk appends reserve once per chunk.
template <typename Char>
constexpr void append(Basic_Format_Buffer<Char> *buffer, const Char *text, usize count) noexcept {
    NOSTD_ASSERT(buffer != nullptr);
    NOSTD_ASSERT(text != nullptr || count == 0);

    while (count > 0) {
        usize room = detail::writable_room(*buffer);
        if (room == 0) {
            if (!detail::make_room(buffer, count)) {
                buffer->dropped += count;
                return;
            }
            room = detail::writable_room(*buffer);
            if (room == 0) {
                buffer->dropped += count;
                return;
            }
        }

        const usize take = room < count ? room : count;
        for (usize index = 0; index < take; index += 1) {
            buffer->data[buffer->size + index] = text[index];
        }
        buffer->size += take;
        text += take;
        count -= take;
    }
}

template <typename Char>
constexpr void append(Basic_Format_Buffer<Char> *buffer, Char value) noexcept {
    NOSTD_ASSERT(buffer != nullptr);
    append(buffer, &value, 1);
}

template <typename Char, usize N>
constexpr void append_ascii(Basic_Format_Buffer<Char> *buffer, const char (&literal)[N]) noexcept {
    NOSTD_ASSERT(buffer != nullptr);
    for (usize index = 0; index + 1 < N; index += 1) {
        append(buffer, static_cast<Char>(static_cast<unsigned char>(literal[index])));
    }
}

template <typename Char>
constexpr void append_ascii(Basic_Format_Buffer<Char> *buffer, const char *text, usize size) noexcept {
    NOSTD_ASSERT(buffer != nullptr);
    NOSTD_ASSERT(text != nullptr || size == 0);
    for (usize index = 0; index < size; index += 1) {
        append(buffer, static_cast<Char>(static_cast<unsigned char>(text[index])));
    }
}

template <Is_Integer T>
[[nodiscard]] constexpr auto as_integer(
        T value,
        Integer_Spec spec = {}) noexcept -> Formatted_Integer<T> {
    return {.value = value, .spec = spec};
}

template <Is_Floating T>
[[nodiscard]] constexpr auto as_float(
        T value,
        Float_Spec spec = {}) noexcept -> Formatted_Float<T> {
    return {.value = value, .spec = spec};
}

template <Is_Floating T>
[[nodiscard]] constexpr auto as_fixed(T value, u8 digits) noexcept -> Formatted_Float<T> {
    Float_Spec spec;
    spec.notation  = Float_Notation::FIXED;
    spec.precision = digits;
    return as_float(value, spec);
}

template <Is_Floating T>
[[nodiscard]] constexpr auto as_scientific(T value, u8 digits) noexcept -> Formatted_Float<T> {
    Float_Spec spec;
    spec.notation  = Float_Notation::SCIENTIFIC;
    spec.precision = digits;
    return as_float(value, spec);
}

template <Is_Floating T>
[[nodiscard]] constexpr auto as_shortest(T value) noexcept -> Formatted_Float<T> {
    Float_Spec spec;
    spec.notation = Float_Notation::SHORTEST;
    return as_float(value, spec);
}

template <Is_Integer T>
[[nodiscard]] constexpr auto as_hex(
        T value,
        u8 min_digits = 0) noexcept -> Formatted_Integer<T> {
    Integer_Spec spec;
    spec.base       = Int_Base::HEX;
    spec.min_digits = min_digits;
    return {.value = value, .spec = spec};
}

template <Is_Integer T>
[[nodiscard]] constexpr auto as_bin(
        T value,
        u8 min_digits = 0) noexcept -> Formatted_Integer<T> {
    Integer_Spec spec;
    spec.base       = Int_Base::BINARY;
    spec.min_digits = min_digits;
    return {.value = value, .spec = spec};
}

template <Is_Integer T>
[[nodiscard]] constexpr auto as_oct(
        T value,
        u8 min_digits = 0) noexcept -> Formatted_Integer<T> {
    Integer_Spec spec;
    spec.base       = Int_Base::OCT;
    spec.min_digits = min_digits;
    return {.value = value, .spec = spec};
}

template <typename T>
    requires (!Is_Array<T>)
[[nodiscard]] constexpr auto align_left(
        const T &value,
        usize width,
        char fill = ' ') noexcept -> Formatted_Aligned<T> {
    return {.value = value, .width = width, .align = Format_Align::LEFT, .fill = fill};
}

template <typename T>
    requires (!Is_Array<T>)
[[nodiscard]] constexpr auto align_right(
        const T &value,
        usize width,
        char fill = ' ') noexcept -> Formatted_Aligned<T> {
    return {.value = value, .width = width, .align = Format_Align::RIGHT, .fill = fill};
}

template <typename T>
    requires (!Is_Array<T>)
[[nodiscard]] constexpr auto align_center(
        const T &value,
        usize width,
        char fill = ' ') noexcept -> Formatted_Aligned<T> {
    return {.value = value, .width = width, .align = Format_Align::CENTER, .fill = fill};
}

template <typename Char>
constexpr void append_u64(Basic_Format_Buffer<Char> *buffer, u64 value, Integer_Spec spec = {}) noexcept;

template <typename Char>
constexpr void append_s64(Basic_Format_Buffer<Char> *buffer, s64 value, Integer_Spec spec = {}) noexcept;

namespace detail {

[[nodiscard]] constexpr u32 get_integer_base(Int_Base base) noexcept {
    switch (base) {
        using enum Int_Base;
        case BINARY:  return 2;
        case OCT:     return 8;
        case HEX:     return 16;
        case DECIMAL: return 10;
    }
    return 10;
}

[[nodiscard]] constexpr char get_digit_glyph(u32 digit, bool upper) noexcept {
    if (digit < 10) return static_cast<char>('0' + digit);
    return static_cast<char>((upper ? 'A' : 'a') + (digit - 10));
}

[[nodiscard]] constexpr char get_prefix_letter(Int_Base base, bool upper) noexcept {
    if (base == Int_Base::BINARY) return upper ? 'B' : 'b';
    if (base == Int_Base::OCT) return upper ? 'O' : 'o';
    return upper ? 'X' : 'x';
}

template <typename Char>
constexpr void append_magnitude(
        Basic_Format_Buffer<Char> *buffer,
        u64 value,
        Integer_Spec spec) noexcept {
    const u32 base = get_integer_base(spec.base);
    Char digits[64];
    usize count = 0;
    do {
        const u32 digit = static_cast<u32>(value % base);
        digits[count]   = static_cast<Char>(get_digit_glyph(digit, spec.upper));
        count += 1;
        value /= base;
    } while (value != 0);

    if (spec.prefix && spec.base != Int_Base::DECIMAL) {
        append(buffer, static_cast<Char>('0'));
        append(buffer, static_cast<Char>(get_prefix_letter(spec.base, spec.upper)));
    }

    usize width = count;
    while (width < spec.min_digits) {
        append(buffer, static_cast<Char>('0'));
        width += 1;
    }
    while (count > 0) {
        count -= 1;
        append(buffer, digits[count]);
    }
}

[[nodiscard]] constexpr u8 get_resolved_precision(Float_Spec spec) noexcept {
    if (spec.precision == FLOAT_PRECISION_DEFAULT) return 6;
    if (spec.precision > 15)                       return 15;
    return spec.precision;
}

template <typename Char>
constexpr void append_fraction(
        Basic_Format_Buffer<Char> *buffer,
        u64 digits,
        u32 width,
        bool keep_zeros) noexcept {
    constexpr u32 capacity = 16;
    Char text[capacity];
    if (width > capacity) width = capacity;
    if (width == 0) return;

    for (u32 index = 0; index < width; index += 1) {
        text[width - 1 - index] = static_cast<Char>('0' + static_cast<u32>(digits % 10));
        digits /= 10;
    }

    u32 end = width;
    if (!keep_zeros) {
        while (end > 0 && text[end - 1] == static_cast<Char>('0')) {
            end -= 1;
        }
    }
    if (end == 0) return;

    append(buffer, static_cast<Char>('.'));
    append(buffer, text, end);
}

template <typename Char>
constexpr u64 append_positive_decimal(
        Basic_Format_Buffer<Char> *buffer,
        f64 value,
        u8 precision,
        bool keep_zeros) noexcept {
    NOSTD_ASSERT(buffer != nullptr);

    const Fixed_Digits parts = fixed_digits(value, precision);
    append_u64(buffer, parts.whole);
    append_fraction(buffer, parts.digits, precision, keep_zeros);
    return parts.whole;
}

template <typename Char>
constexpr void append_ptr(Basic_Format_Buffer<Char> *buffer, const void *pointer) noexcept {
    if (pointer == nullptr) {
        append_ascii(buffer, "null");
        return;
    }

    append_ascii(buffer, "0x");
    uptr bits = reinterpret_cast<uptr>(pointer);
    constexpr usize digit_count = sizeof(uptr) * 2;
    for (usize index = 0; index < digit_count; index += 1) {
        const usize shift = (digit_count - 1 - index) * 4;
        const u32 nibble  = static_cast<u32>((static_cast<u64>(bits) >> shift) & 0xFu);
        const Char digit  = static_cast<Char>(nibble < 10 ? '0' + nibble : 'a' + (nibble - 10));
        append(buffer, digit);
    }
}

template <typename Char>
[[nodiscard]] constexpr auto make_counting_buffer() noexcept -> Basic_Format_Buffer<Char> {
    Basic_Format_Buffer<Char> buffer;
    return buffer;
}

template <typename Source>
[[nodiscard]] constexpr unsigned long long get_code_unit_magnitude(Source value) noexcept {
    if constexpr (sizeof(Source) == 1) {
        return static_cast<unsigned char>(value);
    } else if constexpr (sizeof(Source) == 2) {
        return static_cast<unsigned short>(value);
    } else {
        return static_cast<unsigned int>(value);
    }
}

template <typename T>
concept Always_False = !Is_Same<T, T>;

template <typename T>
struct Is_Character_Array {
    static constexpr bool value = false;
};

template <typename T, usize N>
struct Is_Character_Array<T[N]> {
    static constexpr bool value = Is_Character<T>;
};

template <typename T, usize N>
struct Is_Character_Array<const T[N]> {
    static constexpr bool value = Is_Character<T>;
};

} // namespace detail

template <typename Char>
constexpr void append_u64(Basic_Format_Buffer<Char> *buffer, u64 value, Integer_Spec spec) noexcept {
    NOSTD_ASSERT(buffer != nullptr);
    if (spec.plus) append(buffer, static_cast<Char>('+'));
    detail::append_magnitude(buffer, value, spec);
}

template <typename Char>
constexpr void append_s64(Basic_Format_Buffer<Char> *buffer, s64 value, Integer_Spec spec) noexcept {
    NOSTD_ASSERT(buffer != nullptr);

    if (value < 0) {
        append(buffer, static_cast<Char>('-'));
        const u64 magnitude = static_cast<u64>(-(value + 1)) + 1;
        detail::append_magnitude(buffer, magnitude, spec);
        return;
    }
    if (spec.plus) append(buffer, static_cast<Char>('+'));
    detail::append_magnitude(buffer, static_cast<u64>(value), spec);
}

namespace detail {

template <typename Float>
struct Float_Class {
    bool negative   = false;
    bool nan        = false;
    bool infinite   = false;
    bool zero       = false;
    Float magnitude = {};
};

template <typename Float>
[[nodiscard]] constexpr auto classify_float(Float value) noexcept -> Float_Class<Float> {
    Float_Class<Float> result;
    if constexpr (Is_Same<Float, f32>) {
        const u32 bits     = bit_cast<u32>(value);
        result.negative    = (bits >> 31) != 0;
        const u32 exponent = (bits >> 23) & 0xFFu;
        const u32 fraction = bits & 0x007FFFFFu;
        result.nan         = exponent == 0xFFu && fraction != 0;
        result.infinite    = exponent == 0xFFu && fraction == 0;
        result.zero        = exponent == 0 && fraction == 0;
    } else {
        static_assert(Is_Same<Float, f64>);
        const u64 bits     = bit_cast<u64>(value);
        result.negative    = (bits >> 63) != 0;
        const u64 exponent = (bits >> 52) & 0x7FFull;
        const u64 fraction = bits & 0x000FFFFFFFFFFFFFull;
        result.nan         = exponent == 0x7FFull && fraction != 0;
        result.infinite    = exponent == 0x7FFull && fraction == 0;
        result.zero        = exponent == 0 && fraction == 0;
    }

    if (result.nan)                                         result.negative = false;
    if (!result.nan && !result.infinite && result.negative) result.magnitude = -value;
    else if (!result.nan && !result.infinite)               result.magnitude = value;
    return result;
}

template <typename Char>
constexpr void append_exponent(Basic_Format_Buffer<Char> *buffer, s32 exponent) noexcept {
    append(buffer, static_cast<Char>('e'));
    if (exponent < 0) {
        append(buffer, static_cast<Char>('-'));
        append_u64(buffer, static_cast<u64>(-exponent));
        return;
    }
    append(buffer, static_cast<Char>('+'));
    append_u64(buffer, static_cast<u64>(exponent));
}

template <typename Char>
constexpr void append_shortest_decimal(Basic_Format_Buffer<Char> *buffer, Float_Decimal decimal) noexcept {
    if (decimal.count == 0) {
        append(buffer, static_cast<Char>('0'));
        return;
    }

    char text[DECIMAL_DIGIT_CAPACITY] = {};
    const u32 count                   = decimal.count;
    NOSTD_ASSERT(count <= DECIMAL_DIGIT_CAPACITY, "Decimal digit count (%) exceeds capacity (%)!", count, DECIMAL_DIGIT_CAPACITY);
    for (u32 index = 0; index < count; index += 1) {
        text[index] = static_cast<char>('0' + decimal.digit[index]);
    }

    const s32 exponent = decimal.exponent;
    const bool plain   = shortest_fixed_length(exponent, count) <= shortest_scientific_length(exponent, count);
    if (plain && exponent >= 0) {
        const u32 whole = static_cast<u32>(exponent) + 1;
        if (whole >= count) {
            append_ascii(buffer, text, count);
            for (u32 index = count; index < whole; index += 1) {
                append(buffer, static_cast<Char>('0'));
            }
            return;
        }
        append_ascii(buffer, text, whole);
        append(buffer, static_cast<Char>('.'));
        append_ascii(buffer, text + whole, count - whole);
        return;
    }
    if (plain) {
        append(buffer, static_cast<Char>('0'));
        append(buffer, static_cast<Char>('.'));
        for (s32 index = 0; index < -exponent - 1; index += 1) {
            append(buffer, static_cast<Char>('0'));
        }
        append_ascii(buffer, text, count);
        return;
    }

    append(buffer, static_cast<Char>(text[0]));
    if (count > 1) {
        append(buffer, static_cast<Char>('.'));
        append_ascii(buffer, text + 1, count - 1);
    }
    append_exponent(buffer, exponent);
}

template <typename Char>
constexpr void append_scientific_decimal(
        Basic_Format_Buffer<Char> *buffer,
        Float_Decimal decimal,
        u8 precision,
        bool keep_zeros) noexcept {
    if (decimal.count == 0 || decimal.digits == 0) {
        append(buffer, static_cast<Char>('0'));
        if (keep_zeros && precision > 0) {
            append(buffer, static_cast<Char>('.'));
            for (u8 index = 0; index < precision; index += 1) {
                append(buffer, static_cast<Char>('0'));
            }
        }
        append_exponent(buffer, 0);
        return;
    }

    u64 scale = 1;
    for (u32 index = 1; index < decimal.count; index += 1) {
        scale *= 10;
    }
    append_u64(buffer, decimal.digits / scale);
    append_fraction(buffer, decimal.digits % scale, decimal.count - 1, keep_zeros);
    append_exponent(buffer, decimal.exponent);
}

template <typename Char, typename Float>
constexpr void append_float_value(
        Basic_Format_Buffer<Char> *buffer,
        Float value,
        Float_Spec spec) noexcept {
    const auto kind = classify_float(value);
    if (kind.nan) [[unlikely]] {
        append_ascii(buffer, "nan");
        return;
    }
    if (kind.infinite) [[unlikely]] {
        if (kind.negative) append(buffer, static_cast<Char>('-'));
        else if (spec.plus) append(buffer, static_cast<Char>('+'));
        append_ascii(buffer, "inf");
        return;
    }
    if (kind.negative) append(buffer, static_cast<Char>('-'));
    else if (spec.plus) append(buffer, static_cast<Char>('+'));

    const u8 precision = get_resolved_precision(spec);
    if (spec.notation == Float_Notation::SHORTEST) {
        append_shortest_decimal(buffer, float_to_decimal(kind.magnitude));
        return;
    }
    if (kind.zero && spec.notation != Float_Notation::SCIENTIFIC) {
        append_positive_decimal(buffer, 0.0, precision, spec.keep_zeros);
        return;
    }

    const f64 magnitude   = static_cast<f64>(kind.magnitude);
    const bool general    = spec.notation == Float_Notation::GENERAL;
    const bool scientific = spec.notation == Float_Notation::SCIENTIFIC
            || magnitude >= F64_TWO_POW_64
            || (general && (magnitude >= 1.0e15 || magnitude < 1.0e-6));
    if (scientific) [[unlikely]] {
        const Float_Decimal decimal = float_to_decimal(magnitude, static_cast<u8>(precision + 1));
        append_scientific_decimal(buffer, decimal, precision, spec.keep_zeros);
        return;
    }
    append_positive_decimal(buffer, magnitude, precision, spec.keep_zeros);
}

} // namespace detail

template <typename Char>
constexpr void append_f64(Basic_Format_Buffer<Char> *buffer, f64 value, Float_Spec spec = {}) noexcept {
    NOSTD_ASSERT(buffer != nullptr);
    detail::append_float_value(buffer, value, spec);
}

template <typename Char>
constexpr void append_f32(Basic_Format_Buffer<Char> *buffer, f32 value, Float_Spec spec = {}) noexcept {
    NOSTD_ASSERT(buffer != nullptr);
    detail::append_float_value(buffer, value, spec);
}

// True when value can be stored in Char without changing its code unit.
// A wider unit narrows into a byte only when it is ASCII. This does not transcode.
template <Is_Character Char, Is_Character Source>
[[nodiscard]] constexpr bool code_unit_fits([[maybe_unused]] Source value) noexcept {
    if constexpr (Is_Same<Char, Source> || (sizeof(Char) == 1 && sizeof(Source) == 1)) {
        return true;
    } else {
        const unsigned long long magnitude = detail::get_code_unit_magnitude(value);
        if (sizeof(Char) == 1 && magnitude >= 0x80ull) return false;
        const Char casted = static_cast<Char>(magnitude);
        return detail::get_code_unit_magnitude(casted) == magnitude;
    }
}

template <typename Char, Is_Character Source>
constexpr void append_code_unit(Basic_Format_Buffer<Char> *buffer, Source value) noexcept {
    NOSTD_ASSERT(buffer != nullptr);

    if constexpr (Is_Same<Char, Source>) {
        append(buffer, value);
    } else if constexpr (sizeof(Char) == 1 && sizeof(Source) == 1) {
        append(buffer, static_cast<Char>(static_cast<unsigned char>(value)));
    } else if (code_unit_fits<Char>(value)) {
        append(buffer, static_cast<Char>(detail::get_code_unit_magnitude(value)));
    } else {
        if (buffer->error == Format_Error::NONE) buffer->error = Format_Error::UNREPRESENTABLE_CHAR;
        append(buffer, static_cast<Char>('?'));
    }
}

template <typename Char>
[[nodiscard]] constexpr bool is_empty(const Basic_Format_Buffer<Char> &buffer) noexcept {
    return buffer.data == nullptr || buffer.size == 0;
}

template <typename Char, usize Capacity>
[[nodiscard]] constexpr bool is_empty(const Basic_Format_Text<Char, Capacity> &buffer) noexcept {
    return buffer.size == 0;
}

template <typename Char>
constexpr void format_one(Basic_Format_Buffer<Char> *buffer, bool value) noexcept {
    NOSTD_ASSERT(buffer != nullptr);
    if (value) append_ascii(buffer, "true");
    else append_ascii(buffer, "false");
}

template <typename Char, Is_Character Source>
constexpr void format_one(Basic_Format_Buffer<Char> *buffer, Source value) noexcept {
    NOSTD_ASSERT(buffer != nullptr);
    append_code_unit(buffer, value);
}

template <typename Char, Is_Character Source>
constexpr void format_one(Basic_Format_Buffer<Char> *buffer, const Source *cstring) noexcept {
    NOSTD_ASSERT(buffer != nullptr);

    if (cstring == nullptr) {
        append_ascii(buffer, "null");
        return;
    }
    usize count = 0;
    while (cstring[count] != Source{}) {
        count += 1;
    }
    for (usize index = 0; index < count; index += 1) {
        append_code_unit(buffer, cstring[index]);
    }
}

template <typename Char>
constexpr void format_one(Basic_Format_Buffer<Char> *buffer, decltype(nullptr)) noexcept {
    NOSTD_ASSERT(buffer != nullptr);
    append_ascii(buffer, "null");
}

template <typename Char, Is_Signed_Integer T>
constexpr void format_one(Basic_Format_Buffer<Char> *buffer, T value) noexcept {
    NOSTD_ASSERT(buffer != nullptr);
    append_s64(buffer, static_cast<s64>(value));
}

template <typename Char, Is_Unsigned_Integer T>
constexpr void format_one(Basic_Format_Buffer<Char> *buffer, T value) noexcept {
    NOSTD_ASSERT(buffer != nullptr);
    append_u64(buffer, static_cast<u64>(value));
}

template <typename Char>
constexpr void format_one(Basic_Format_Buffer<Char> *buffer, f32 value) noexcept {
    NOSTD_ASSERT(buffer != nullptr);
    append_f32(buffer, value);
}

template <typename Char>
constexpr void format_one(Basic_Format_Buffer<Char> *buffer, f64 value) noexcept {
    NOSTD_ASSERT(buffer != nullptr);
    append_f64(buffer, value);
}

template <typename Char>
inline void format_one(Basic_Format_Buffer<Char> *buffer, const void *pointer) noexcept {
    NOSTD_ASSERT(buffer != nullptr);
    detail::append_ptr(buffer, pointer);
}

template <typename Char>
inline void format_one(Basic_Format_Buffer<Char> *buffer, void *pointer) noexcept {
    NOSTD_ASSERT(buffer != nullptr);
    detail::append_ptr(buffer, pointer);
}

template <typename Char>
constexpr void format_one(Basic_Format_Buffer<Char> *buffer, Format_Error value) noexcept {
    NOSTD_ASSERT(buffer != nullptr);
    const Format_Error_Text text = get_format_error_text(value);
    append_ascii(buffer, text.data, text.size);
}

template <typename Char, typename T>
constexpr void format_one(Basic_Format_Buffer<Char> *buffer, const Formatted_Integer<T> &value) noexcept {
    NOSTD_ASSERT(buffer != nullptr);

    if constexpr (Is_Signed_Integer<T>) {
        append_s64(buffer, static_cast<s64>(value.value), value.spec);
    } else {
        append_u64(buffer, static_cast<u64>(value.value), value.spec);
    }
}

template <typename Char, typename T>
constexpr void format_one(Basic_Format_Buffer<Char> *buffer, const Formatted_Float<T> &value) noexcept {
    NOSTD_ASSERT(buffer != nullptr);

    if constexpr (Is_Same<T, f32>) {
        append_f32(buffer, value.value, value.spec);
    } else {
        append_f64(buffer, static_cast<f64>(value.value), value.spec);
    }
}

template <typename Char, Is_Character Source, usize N>
constexpr void format_argument(Basic_Format_Buffer<Char> *buffer, const Source (&literal)[N]) noexcept {
    NOSTD_ASSERT(buffer != nullptr);

    const usize count = literal[N - 1] == Source{} ? N - 1 : N;
    for (usize index = 0; index < count; index += 1) {
        append_code_unit(buffer, literal[index]);
    }
}

template <typename Char, typename T>
constexpr void format_argument(Basic_Format_Buffer<Char> *buffer, const T &value) noexcept {
    NOSTD_ASSERT(buffer != nullptr);

    if constexpr (requires { format_one(buffer, value); }) {
        format_one(buffer, value);
    } else {
        static_assert(
                detail::Always_False<T>,
                "No format_one overload for this argument type; define format_one(Basic_Format_Buffer<Char> *, const Your_Type &)!");
    }
}

template <Is_Character Char, typename T>
constexpr void format_array(Basic_Format_Buffer<Char> *buffer, const T *data, usize size) noexcept {
    NOSTD_ASSERT(buffer != nullptr);
    NOSTD_ASSERT(data != nullptr || size == 0);

    append(buffer, static_cast<Char>('['));
    for (usize index = 0; index < size; index += 1) {
        if (index > 0) append_ascii(buffer, ", ");
        format_argument(buffer, data[index]);
    }
    append(buffer, static_cast<Char>(']'));
}

template <typename Char, typename T>
constexpr void format_one(Basic_Format_Buffer<Char> *buffer, const Formatted_Aligned<T> &aligned) noexcept {
    NOSTD_ASSERT(buffer != nullptr);

    Basic_Format_Buffer<Char> counted = detail::make_counting_buffer<Char>();
    format_argument(&counted, aligned.value);
    const usize content = counted.dropped;

    usize pad = 0;
    if (aligned.width > content) pad = aligned.width - content;

    usize left  = 0;
    usize right = 0;
    if (aligned.align == Format_Align::RIGHT) {
        left = pad;
    } else if (aligned.align == Format_Align::CENTER) {
        left  = pad / 2;
        right = pad - left;
    } else {
        right = pad;
    }

    const Char fill = aligned.fill == 0
            ? static_cast<Char>(' ')
            : static_cast<Char>(static_cast<unsigned char>(aligned.fill));
    for (usize index = 0; index < left; index += 1) {
        append(buffer, fill);
    }
    format_argument(buffer, aligned.value);
    for (usize index = 0; index < right; index += 1) {
        append(buffer, fill);
    }

    if (buffer->error == Format_Error::NONE && counted.error != Format_Error::NONE) {
        buffer->error = counted.error;
    }
}

template <typename Char, typename T>
concept Is_Formattable =
        detail::Is_Character_Array<T>::value ||
        requires (Basic_Format_Buffer<Char> *buffer, const T &value) {
            format_one(buffer, value);
        };

namespace detail {

template <typename T>
    requires Is_Formattable<char, T>
void write_custom_diagnostic(Diagnostic_Format_Hook, Format_Buffer *buffer, const T &value) noexcept {
    format_argument(buffer, value);
}

template <typename Char, typename T>
constexpr bool argument_is_formattable() noexcept {
    if constexpr (Is_Character_Array<T>::value) {
        return true;
    } else {
        return Is_Formattable<Char, T>;
    }
}

template <typename Char, typename... Args>
constexpr void require_formattable() noexcept {
    static_assert(
            (argument_is_formattable<Char, Args>() && ...),
            "No format_one overload for this argument type; define format_one(Basic_Format_Buffer<Char> *, const Your_Type &)!");
}

template <typename Char>
constexpr void note_error(Basic_Format_Buffer<Char> *buffer, Format_Error error) noexcept {
    if (buffer->error == Format_Error::NONE) buffer->error = error;
}

template <typename Char>
[[nodiscard]] constexpr Format_Error finish_format(Basic_Format_Buffer<Char> *buffer) noexcept {
    terminate(buffer);
    if (buffer->error != Format_Error::NONE) return buffer->error;
    if (buffer->dropped > 0) return Format_Error::TRUNCATED;
    return Format_Error::NONE;
}

template <typename Char>
constexpr void append_missing(Basic_Format_Buffer<Char> *buffer, usize index) noexcept {
    append_ascii(buffer, "<missing arg ");
    append_u64(buffer, static_cast<u64>(index + 1));
    append(buffer, static_cast<Char>('>'));
}

template <typename Char>
constexpr void append_bad_index(Basic_Format_Buffer<Char> *buffer) noexcept {
    append_ascii(buffer, "<bad index>");
}

template <typename Char>
constexpr void append_bad_directive(Basic_Format_Buffer<Char> *buffer) noexcept {
    append_ascii(buffer, "<bad directive>");
}

template <typename Char, typename Arg>
constexpr void format_arg_if(
        Basic_Format_Buffer<Char> *buffer,
        usize target,
        usize index,
        const Arg &arg) noexcept {
    if (target == index) format_argument(buffer, arg);
}

template <typename Char, usize... Indices, typename... Args>
constexpr void write_indexed_arg(
        Basic_Format_Buffer<Char> *buffer,
        usize target,
        Index_Sequence<Indices...>,
        const Args &...args) noexcept {
    if (target >= sizeof...(Args)) {
        append_missing(buffer, target);
        return;
    }
    (format_arg_if(buffer, target, Indices, args), ...);
}

template <typename Char, typename... Args>
constexpr void write_arg(Basic_Format_Buffer<Char> *buffer, usize target, const Args &...args) noexcept {
    if constexpr (sizeof...(Args) == 0) {
        append_missing(buffer, target);
    } else {
        write_indexed_arg(buffer, target, Make_Index_Sequence<sizeof...(Args)>{}, args...);
    }
}

template <typename Char>
constexpr void append_format_bytes(Basic_Format_Buffer<Char> *buffer, const char *bytes, usize count) noexcept {
    if constexpr (Is_Same<Char, char>) {
        append(buffer, bytes, count);
    } else {
        for (usize index = 0; index < count; index += 1) {
            append(buffer, static_cast<Char>(static_cast<unsigned char>(bytes[index])));
        }
    }
}

template <typename Char, typename Write_Argument>
constexpr void format_tokens(
        Basic_Format_Buffer<Char> *buffer,
        const char *fmt,
        usize fmt_size,
        const Write_Argument &write_argument) noexcept {
    NOSTD_ASSERT(buffer != nullptr);
    NOSTD_ASSERT(fmt != nullptr || fmt_size == 0);

    usize cursor   = 0;
    usize implicit = 0;
    while (true) {
        const Format_Token token = next_token(fmt, fmt_size, &cursor, &implicit);
        using enum Format_Token_Kind;
        if (token.kind == END) return;
        if (token.kind == LITERAL) {
            append_format_bytes(buffer, fmt + token.begin, token.end - token.begin);
            continue;
        }
        if (token.kind == PERCENT) {
            append(buffer, static_cast<Char>('%'));
            continue;
        }
        if (token.kind == SKIP) continue;
        if (token.kind == BAD_INDEX) {
            append_bad_index(buffer);
            continue;
        }
        if (token.kind == INVALID_DIRECTIVE) {
            append_bad_directive(buffer);
            continue;
        }
        write_argument(buffer, token.index);
    }
}

template <typename Char, typename... Args>
constexpr void format_to_unchecked(
        Basic_Format_Buffer<Char> *buffer, const char *fmt, usize size, const Args &...args) noexcept {
    format_tokens(buffer, fmt, size, [&](Basic_Format_Buffer<Char> *output, usize index) noexcept {
        write_arg(output, index, args...);
    });
}

template <typename Char>
constexpr void check_runtime_format(
        Basic_Format_Buffer<Char> *buffer, const char *text, usize size, usize count) noexcept {
    const Format_Check check = check_format(text, size, count);
    if (check.error == Format_Error::NONE) [[likely]] {
        return;
    }

    note_error(buffer, check.error);
    NOSTD_ASSERT(check.error != Format_Error::MISSING_ARGUMENT, "Format string has more placeholders than arguments!");
    NOSTD_ASSERT(check.error != Format_Error::INDEX_OUT_OF_RANGE, "Format string has an invalid placeholder index!");
    NOSTD_ASSERT(check.error != Format_Error::UNUSED_ARGUMENT, "Format string leaves an argument unused!");
    NOSTD_ASSERT(check.error != Format_Error::INVALID_DIRECTIVE, "Format string has an invalid directive!");
}

} // namespace detail

template <typename Char, typename... Args>
constexpr Format_Error format_to(
        Basic_Format_Buffer<Char> *buffer,
        Identity<Format_String<Args...>> fmt,
        const Args &...args) noexcept {
    NOSTD_ASSERT(buffer != nullptr);

    detail::require_formattable<Char, Args...>();
    detail::format_to_unchecked(buffer, fmt.data, fmt.size, args...);
    return detail::finish_format(buffer);
}

template <typename Char, typename... Args>
constexpr Format_Error format_to(
        Basic_Format_Buffer<Char> *buffer,
        const Runtime_Format_String &fmt,
        const Args &...args) noexcept {
    NOSTD_ASSERT(buffer != nullptr);

    detail::require_formattable<Char, Args...>();
    detail::check_runtime_format(buffer, fmt.data, fmt.size, sizeof...(Args));
    detail::format_to_unchecked(buffer, fmt.data, fmt.size, args...);
    return detail::finish_format(buffer);
}

template <typename Char, usize Capacity, typename... Args>
constexpr Format_Error format_to(
        Basic_Format_Text<Char, Capacity> *text,
        Identity<Format_String<Args...>> fmt,
        const Args &...args) noexcept {
    NOSTD_ASSERT(text != nullptr);

    Basic_Format_Buffer<Char> buffer;
    init(&buffer, text->data, Capacity);
    const Format_Error error = format_to(&buffer, fmt, args...);
    text->size               = buffer.size;
    text->dropped            = buffer.dropped;
    text->error              = error;
    return error;
}

template <typename Char, usize Capacity, typename... Args>
constexpr Format_Error format_to(
        Basic_Format_Text<Char, Capacity> *text,
        const Runtime_Format_String &fmt,
        const Args &...args) noexcept {
    NOSTD_ASSERT(text != nullptr);

    Basic_Format_Buffer<Char> buffer;
    init(&buffer, text->data, Capacity);
    const Format_Error error = format_to(&buffer, fmt, args...);
    text->size               = buffer.size;
    text->dropped            = buffer.dropped;
    text->error              = error;
    return error;
}

template <usize Capacity, typename Char = char, typename... Args>
[[nodiscard]] constexpr auto format(
        Identity<Format_String<Args...>> fmt,
        const Args &...args) noexcept -> Basic_Format_Text<Char, Capacity> {
    Basic_Format_Text<Char, Capacity> text;
    format_to(&text, fmt, args...);
    return text;
}

template <usize Capacity, typename Char = char, typename... Args>
[[nodiscard]] constexpr auto format(
        const Runtime_Format_String &fmt,
        const Args &...args) noexcept -> Basic_Format_Text<Char, Capacity> {
    Basic_Format_Text<Char, Capacity> text;
    format_to(&text, fmt, args...);
    return text;
}

// Declared in mem/common.hpp. format.hpp can be reached from that header before the
// definition, through assert.hpp, so the name has to be visible here.
[[nodiscard]] constexpr bool multiply_sizes(usize count, usize size, usize *result) noexcept;

namespace detail {

[[nodiscard]] NOSTD_API void *resize_format_bytes(
        void *memory,
        usize old_size,
        usize new_size,
        usize alignment,
        bool temporary) noexcept;

NOSTD_API void free_format_bytes(void *memory) noexcept;

template <typename Char>
struct Format_Spill {
    Char *block    = nullptr;
    usize bytes    = 0;
    usize minimum  = FORMAT_TEXT_CAPACITY;
    bool temporary = false;
};

// The first call copies any stack prefix into `spill`'s allocator.
// Later calls grow that block. format() uses the default allocator.
// tformat() uses temporary storage and starts with no stack prefix.
template <typename Char>
bool grow_format_spill(void *user, Basic_Format_Buffer<Char> *buffer, usize needed) noexcept {
    NOSTD_ASSERT(user != nullptr);
    NOSTD_ASSERT(buffer != nullptr);

    auto *spill           = static_cast<Format_Spill<Char> *>(user);
    const usize old_chars = spill->block == nullptr ? buffer->capacity : spill->bytes / sizeof(Char);
    const usize new_chars = grow_capacity(old_chars, needed, spill->minimum);
    usize new_bytes       = 0;
    if (!multiply_sizes(new_chars, sizeof(Char), &new_bytes)) [[unlikely]] {
        buffer->error = Format_Error::ALLOCATION_FAILED;
        return false;
    }

    void *memory = resize_format_bytes(
            spill->block,
            spill->block == nullptr ? 0 : spill->bytes,
            new_bytes,
            alignof(Char),
            spill->temporary);
    if (memory == nullptr) [[unlikely]] {
        buffer->error = Format_Error::ALLOCATION_FAILED;
        return false;
    }

    auto *chars = static_cast<Char *>(memory);
    if (spill->block == nullptr && buffer->data != nullptr && buffer->size > 0) {
        copy_memory(chars, buffer->data, buffer->size * sizeof(Char));
    }
    if (buffer->size < new_chars) chars[buffer->size] = Char{};

    spill->block     = chars;
    spill->bytes     = new_bytes;
    buffer->data     = chars;
    buffer->capacity = new_chars;
    return true;
}

template <typename Char, typename Format, typename... Args>
auto format_spill_runtime(const Format &fmt, const Args &...args) noexcept
        -> Basic_Format_Text<Char, FORMAT_TEXT_CAPACITY> {
    Basic_Format_Text<Char, FORMAT_TEXT_CAPACITY> text;
    Format_Spill<Char> spill;
    Basic_Format_Buffer<Char> buffer;
    init(&buffer, text.data, FORMAT_TEXT_CAPACITY);
    buffer.overflow = grow_format_spill<Char>;
    buffer.user     = &spill;

    const Format_Error error = format_to(&buffer, fmt, args...);
    text.size      = buffer.size;
    text.dropped   = buffer.dropped;
    text.error     = error;
    text.allocated = spill.block;
    return text;
}

template <typename Char, typename Format, typename... Args>
constexpr auto format_with_spill(const Format &fmt, const Args &...args) noexcept
        -> Basic_Format_Text<Char, FORMAT_TEXT_CAPACITY> {
    // Constant evaluation keeps the stack buffer, so a longer result is truncated.
    if consteval {
        Basic_Format_Text<Char, FORMAT_TEXT_CAPACITY> text;
        format_to(&text, fmt, args...);
        return text;
    } else {
        return format_spill_runtime<Char>(fmt, args...);
    }
}

template <typename Char, typename Format, typename... Args>
auto tformat_runtime(const Format &fmt, const Args &...args) noexcept -> Basic_Temporary_Format<Char> {
    Format_Spill<Char> spill;
    spill.minimum   = FORMAT_TEMPORARY_CAPACITY;
    spill.temporary = true;

    Basic_Format_Buffer<Char> buffer;
    init(&buffer, static_cast<Char *>(nullptr), 0);
    buffer.overflow = grow_format_spill<Char>;
    buffer.user     = &spill;

    const Format_Error error = format_to(&buffer, fmt, args...);
    Basic_Temporary_Format<Char> text;
    text.data    = spill.block;
    text.size    = buffer.size;
    text.dropped = buffer.dropped;
    text.error   = error;
    return text;
}

} // namespace detail

// Stack buffer of FORMAT_TEXT_CAPACITY, including the trailing NUL. When the text
// outgrows it, the full result is allocated from the default allocator and
// `allocated` points at it until destroy(). format<Capacity>() fills its own array
// and truncates. format(allocator, ...) returns a String from that allocator alone.
template <typename Char = char, typename... Args>
[[nodiscard]] constexpr auto format(
        Identity<Format_String<Args...>> fmt,
        const Args &...args) noexcept -> Basic_Format_Text<Char, FORMAT_TEXT_CAPACITY> {
    return detail::format_with_spill<Char>(fmt, args...);
}

template <typename Char = char, typename... Args>
[[nodiscard]] constexpr auto format(
        const Runtime_Format_String &fmt,
        const Args &...args) noexcept -> Basic_Format_Text<Char, FORMAT_TEXT_CAPACITY> {
    return detail::format_with_spill<Char>(fmt, args...);
}

// Frees `allocated` through the default allocator. A result that fit in `data` is cleared.
template <typename Char, usize Capacity>
constexpr void destroy(Basic_Format_Text<Char, Capacity> *text) noexcept {
    NOSTD_ASSERT(text != nullptr);
    if (text->allocated != nullptr) {
        if !consteval {
            detail::free_format_bytes(text->allocated);
        }
    }
    *text = {};
}

// Allocates the buffer from temporary storage, including a trailing NUL.
// A short result does not use the stack. The text stays until rewind or
// destroy_temporary_storage.
template <typename Char = char, typename... Args>
[[nodiscard]] auto tformat(
        Identity<Format_String<Args...>> fmt,
        const Args &...args) noexcept -> Basic_Temporary_Format<Char> {
    return detail::tformat_runtime<Char>(fmt, args...);
}

template <typename Char = char, typename... Args>
[[nodiscard]] auto tformat(
        const Runtime_Format_String &fmt,
        const Args &...args) noexcept -> Basic_Temporary_Format<Char> {
    return detail::tformat_runtime<Char>(fmt, args...);
}

} // namespace nostd
