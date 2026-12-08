#pragma once

#include <nostd/meta.hpp>
#include <nostd/types.hpp>

namespace nostd {

struct Allocator;
enum class Standard_Stream : u8;

enum class Format_Error : u8 {
    NONE,
    MISSING_ARGUMENT,
    INDEX_OUT_OF_RANGE,
    UNUSED_ARGUMENT,
    UNREPRESENTABLE_CHAR,
    TRUNCATED,
    WRITE_FAILED,
    ALLOCATION_FAILED,
    INVALID_DIRECTIVE,
};

// Result of scanning a format string. position is the first bad '%' or, for
// UNUSED_ARGUMENT, the 0-based index of the first unused argument.
struct Format_Check {
    Format_Error error = Format_Error::NONE;
    usize position     = 0;
    u64 used           = 0;
};

// Literal text for a format error. data is a NUL-terminated string constant.
struct Format_Error_Text {
    const char *data = nullptr;
    usize size       = 0;
};

[[nodiscard]] constexpr Format_Error_Text get_format_error_text(Format_Error error) noexcept {
    Format_Error_Text text{};
    switch (error) {
        using enum Format_Error;
        case NONE:                 text.data = "none"; text.size = 4; break;
        case MISSING_ARGUMENT:     text.data = "missing argument"; text.size = 16; break;
        case INDEX_OUT_OF_RANGE:   text.data = "index out of range"; text.size = 18; break;
        case UNUSED_ARGUMENT:      text.data = "unused argument"; text.size = 15; break;
        case UNREPRESENTABLE_CHAR: text.data = "unrepresentable char"; text.size = 20; break;
        case TRUNCATED:            text.data = "truncated"; text.size = 9; break;
        case WRITE_FAILED:         text.data = "write failed"; text.size = 12; break;
        case ALLOCATION_FAILED:    text.data = "allocation failed"; text.size = 17; break;
        case INVALID_DIRECTIVE:    text.data = "invalid directive"; text.size = 17; break;
    }

    if (text.data == nullptr) [[unlikely]] {
        text.data = "unknown";
        text.size = 7;
    }
    return text;
}

namespace detail {

template <typename T>
struct Is_Bounded_Char_Array {
    static constexpr bool value = false;
};

template <usize N>
struct Is_Bounded_Char_Array<char[N]> {
    static constexpr bool value = true;
};

template <usize N>
struct Is_Bounded_Char_Array<const char[N]> {
    static constexpr bool value = true;
};

// Not constexpr on purpose. A bad literal calls one of these from a consteval
// constructor, and the function name is the compiler diagnostic.
inline void format_string_has_more_placeholders_than_arguments() noexcept {}
inline void format_string_has_an_invalid_placeholder_index() noexcept {}
inline void format_string_leaves_an_argument_unused() noexcept {}
inline void format_string_has_an_invalid_directive() noexcept {}

constexpr bool is_format_digit(char value) noexcept {
    return value >= '0' && value <= '9';
}

constexpr bool is_format_letter(char value) noexcept {
    return (value >= 'A' && value <= 'Z') || (value >= 'a' && value <= 'z');
}

enum class Format_Token_Kind : u8 {
    END,
    LITERAL,
    PERCENT,
    ARGUMENT,
    SKIP,
    BAD_INDEX,
    INVALID_DIRECTIVE,
};

// One piece of a format string. begin is the first consumed byte. end is one
// past the last consumed byte. index is the argument selected by ARGUMENT.
struct Format_Token {
    Format_Token_Kind kind = Format_Token_Kind::END;
    usize begin            = 0;
    usize end              = 0;
    usize index            = 0;
};

// Reads a 1-based index. The cursor must already be on a digit from '1' to '9'.
constexpr bool parse_index(const char *data, usize size, usize *cursor, usize *index) noexcept {
    usize value = 0;
    bool overflow = false;
    usize position = *cursor;
    while (position < size && is_format_digit(data[position])) {
        const u32 digit = static_cast<u32>(data[position] - '0');
        if (value > (USIZE_MAX - digit) / 10) overflow = true;
        else                                  value = value * 10 + digit;
        position += 1;
    }

    *cursor = position;
    if (overflow || value == 0) return false;
    *index = value - 1;
    return true;
}

// '%' takes the next argument, including a trailing '%'. '%%' is a literal
// percent. '%N' (N >= 1) selects a 1-based argument and moves the implicit
// cursor to the argument after it. '%0' is a normal '%'. '%00' writes nothing
// and does not consume an argument. '%01' is the next argument followed by a
// literal '1'. '%' followed by a letter is an invalid directive.
// implicit is updated when an argument is selected.
constexpr Format_Token next_token(
        const char *data,
        usize size,
        usize *cursor,
        usize *implicit) noexcept {
    Format_Token token{};
    usize position = *cursor;
    token.begin    = position;
    if (data == nullptr || position >= size) {
        token.end = position;
        return token;
    }

    if (data[position] != '%') {
        while (position < size && data[position] != '%') {
            position += 1;
        }
        token.kind = Format_Token_Kind::LITERAL;
        token.end  = position;
        *cursor = position;
        return token;
    }

    position += 1;
    if (position >= size) {
        token.kind  = Format_Token_Kind::ARGUMENT;
        token.index = *implicit;
        token.end   = position;
        *cursor = position;
        *implicit += 1;
        return token;
    }

    const char next = data[position];
    if (next == '%') {
        token.kind = Format_Token_Kind::PERCENT;
        token.end  = position + 1;
        *cursor = token.end;
        return token;
    }

    if (is_format_letter(next)) {
        token.kind = Format_Token_Kind::INVALID_DIRECTIVE;
        token.end  = position + 1;
        *cursor = token.end;
        return token;
    }

    if (is_format_digit(next)) {
        if (next == '0') {
            position += 1;
            if (position < size && data[position] == '0') {
                token.kind = Format_Token_Kind::SKIP;
                token.end  = position + 1;
                *cursor = token.end;
                return token;
            }
            token.kind  = Format_Token_Kind::ARGUMENT;
            token.index = *implicit;
            token.end   = position;
            *cursor = position;
            *implicit += 1;
            return token;
        }

        usize index = 0;
        if (!parse_index(data, size, &position, &index)) {
            token.kind = Format_Token_Kind::BAD_INDEX;
            token.end  = position;
            *cursor = position;
            return token;
        }
        token.kind  = Format_Token_Kind::ARGUMENT;
        token.index = index;
        token.end   = position;
        *cursor = position;
        *implicit = index + 1;
        return token;
    }

    token.kind  = Format_Token_Kind::ARGUMENT;
    token.index = *implicit;
    token.end   = position;
    *cursor = position;
    *implicit += 1;
    return token;
}

constexpr void report_format_check(Format_Check check) noexcept {
    switch (check.error) {
        using enum Format_Error;
        case MISSING_ARGUMENT:
            format_string_has_more_placeholders_than_arguments();
            return;
        case INDEX_OUT_OF_RANGE:
            format_string_has_an_invalid_placeholder_index();
            return;
        case UNUSED_ARGUMENT:
            format_string_leaves_an_argument_unused();
            return;
        case INVALID_DIRECTIVE:
            format_string_has_an_invalid_directive();
            return;
        default: return;
    }
}

constexpr void mark_used(Format_Check *check, usize index) noexcept {
    if (index < 64) check->used |= u64{1} << index;
}

} // namespace detail

// '%' takes the next argument. '%%' is a literal percent. '%N' (N >= 1) selects
// a 1-based argument and moves the implicit cursor to the argument after it.
// '%0' is a normal '%'. '%00' writes nothing and does not consume an argument.
// '%01' is the next argument followed by a literal '1'. A trailing '%' is still
// a placeholder. '%' followed by a letter is invalid.
// Arguments past the first 64 count as used. The first placeholder error wins.
[[nodiscard]] constexpr Format_Check check_format(
        const char *text,
        usize size,
        usize argument_count) noexcept {
    Format_Check result{};
    if (text == nullptr) {
        if (size != 0) return result;
        size = 0;
    }

    usize cursor = 0;
    usize implicit = 0;
    while (true) {
        const detail::Format_Token token = detail::next_token(text, size, &cursor, &implicit);
        using enum detail::Format_Token_Kind;
        if (token.kind == END) break;
        if (token.kind == LITERAL || token.kind == PERCENT || token.kind == SKIP) continue;
        if (token.kind == BAD_INDEX) {
            result.error    = Format_Error::INDEX_OUT_OF_RANGE;
            result.position = token.begin;
            return result;
        }
        if (token.kind == INVALID_DIRECTIVE) {
            result.error    = Format_Error::INVALID_DIRECTIVE;
            result.position = token.begin;
            return result;
        }
        if (token.index >= argument_count) {
            result.error    = Format_Error::MISSING_ARGUMENT;
            result.position = token.begin;
            return result;
        }
        detail::mark_used(&result, token.index);
    }

    const usize tracked = argument_count < 64 ? argument_count : 64;
    for (usize index = 0; index < tracked; index += 1) {
        if ((result.used & (u64{1} << index)) == 0) {
            result.error    = Format_Error::UNUSED_ARGUMENT;
            result.position = index;
            return result;
        }
    }
    return result;
}

// A string literal is checked against Args at compile time.
template <typename... Args>
struct Basic_Format_String {
    const char *data = nullptr;
    usize size       = 0;

    template <usize N>
    consteval Basic_Format_String(const char (&literal)[N]) noexcept
            : data(literal)
            , size(literal[N - 1] == '\0' ? N - 1 : N) {
        detail::report_format_check(check_format(data, size, sizeof...(Args)));
    }

    // Allocator and Standard_Stream are real leading arguments of format() and print().
    // A conversion from them would make format(allocator, "%", x) and print(stream, "%", x) ambiguous.
    template <typename T>
        requires (!detail::Is_Bounded_Char_Array<T>::value &&
                  !Is_Same<Remove_CVRef_Type<T>, Allocator> &&
                  !Is_Same<Remove_CVRef_Type<T>, Standard_Stream>)
    consteval Basic_Format_String(const T & /*value*/) noexcept {
        static_assert(sizeof(T) == 0, "Use runtime_format(view) for dynamic format strings!");
    }
};

template <typename... Args>
using Format_String = Basic_Format_String<Args...>;

// A dynamic format string. Build it with runtime_format. It is checked when formatted.
struct Runtime_Format_String {
    const char *data = nullptr;
    usize size       = 0;
};

[[nodiscard]] constexpr Runtime_Format_String runtime_format(const char *text, usize size) noexcept {
    Runtime_Format_String result{};
    result.data = text;
    result.size = size;
    return result;
}

template <usize N>
[[nodiscard]] constexpr Runtime_Format_String runtime_format(const char (&literal)[N]) noexcept {
    Runtime_Format_String result{};
    result.data = literal;
    result.size = literal[N - 1] == '\0' ? N - 1 : N;
    return result;
}

} // namespace nostd
