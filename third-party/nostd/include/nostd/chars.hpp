#pragma once

#include <nostd/meta.hpp>
#include <nostd/types.hpp>

namespace nostd {

// ASCII code units. A char in a UTF-8 string is one byte, so these do not
// change É. Code-point case mapping is to_lower(u32) in unicode.hpp.

template <Is_Character Char>
[[nodiscard]] constexpr Char to_lower(Char value) noexcept {
    if (value >= static_cast<Char>('A') && value <= static_cast<Char>('Z')) {
        return static_cast<Char>(value + (static_cast<Char>('a') - static_cast<Char>('A')));
    }
    return value;
}

template <Is_Character Char>
[[nodiscard]] constexpr Char to_upper(Char value) noexcept {
    if (value >= static_cast<Char>('a') && value <= static_cast<Char>('z')) {
        return static_cast<Char>(value - (static_cast<Char>('a') - static_cast<Char>('A')));
    }
    return value;
}

template <Is_Character Char>
[[nodiscard]] constexpr bool is_lower(Char value) noexcept {
    return value >= static_cast<Char>('a') && value <= static_cast<Char>('z');
}

template <Is_Character Char>
[[nodiscard]] constexpr bool is_upper(Char value) noexcept {
    return value >= static_cast<Char>('A') && value <= static_cast<Char>('Z');
}

template <Is_Character Char>
[[nodiscard]] constexpr bool is_alpha(Char value) noexcept {
    return (value >= static_cast<Char>('a') && value <= static_cast<Char>('z')) ||
           (value >= static_cast<Char>('A') && value <= static_cast<Char>('Z'));
}

template <Is_Character Char>
[[nodiscard]] constexpr bool is_digit(Char value) noexcept {
    return value >= static_cast<Char>('0') && value <= static_cast<Char>('9');
}

template <Is_Character Char>
[[nodiscard]] constexpr bool is_alnum(Char value) noexcept {
    return is_alpha(value) || is_digit(value);
}

template <Is_Character Char>
[[nodiscard]] constexpr bool is_hex_digit(Char value) noexcept {
    return is_digit(value) ||
           (value >= static_cast<Char>('a') && value <= static_cast<Char>('f')) ||
           (value >= static_cast<Char>('A') && value <= static_cast<Char>('F'));
}

template <Is_Character Char>
[[nodiscard]] constexpr bool is_space(Char value) noexcept {
    return value == static_cast<Char>(' ') || value == static_cast<Char>('\t') ||
           value == static_cast<Char>('\r') || value == static_cast<Char>('\n');
}

template <Is_Character Char>
[[nodiscard]] constexpr bool is_print(Char value) noexcept {
    if constexpr (sizeof(Char) == 1) {
        const u8 byte = static_cast<u8>(value);
        return byte >= 0x20 && byte < 0x7F;
    } else {
        return value >= static_cast<Char>(0x20) && value < static_cast<Char>(0x7F);
    }
}

} // namespace nostd
