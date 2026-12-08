#pragma once

#include <nostd/array.hpp>
#include <nostd/format.hpp>
#include <nostd/io.hpp>
#include <nostd/mem/common.hpp>
#include <nostd/mem/temporary_storage.hpp>
#include <nostd/meta.hpp>
#include <nostd/platform.hpp>
#include <nostd/string.hpp>
#include <nostd/string_view.hpp>
#include <nostd/types.hpp>

namespace nostd {

// Stack storage for one formatted print, including the trailing NUL.
// Text that outgrows it is allocated from temporary storage, written, and rewound
// before print returns. An allocator argument is the only storage and is freed
// before return.
constexpr usize PRINT_BUFFER_CAPACITY = 1024;

namespace detail {

// First block when the caller passes an allocator and the stack buffer is skipped.
constexpr usize PRINT_ALLOCATOR_CAPACITY = 64;

struct Print_Memory {
    Allocator allocator;
    bool temporary   = false;
    bool spilled     = false;
    Arena_Mark mark;
    char *block      = nullptr;
    usize block_size = 0;
};

inline bool print_overflow(void *user, Format_Buffer *buffer, usize needed) noexcept {
    NOSTD_ASSERT(user != nullptr);
    NOSTD_ASSERT(buffer != nullptr);

    auto *memory          = static_cast<Print_Memory *>(user);
    const usize old_chars = memory->block == nullptr ? buffer->capacity : memory->block_size;
    const usize minimum   = memory->temporary ? PRINT_BUFFER_CAPACITY : PRINT_ALLOCATOR_CAPACITY;
    const usize new_chars = grow_capacity(old_chars, needed, minimum);

    if (memory->temporary && !memory->spilled) {
        memory->mark      = get_temporary_mark();
        memory->allocator = get_temporary_allocator();
        memory->spilled   = true;
    }

    char *block = static_cast<char *>(resize(
            memory->allocator,
            memory->block,
            memory->block == nullptr ? 0 : memory->block_size,
            new_chars));
    if (block == nullptr) [[unlikely]] {
        buffer->error = Format_Error::ALLOCATION_FAILED;
        return false;
    }

    if (memory->block == nullptr && buffer->data != nullptr && buffer->size > 0) {
        copy_memory(block, buffer->data, buffer->size);
    }
    if (buffer->size < new_chars) block[buffer->size] = '\0';

    memory->block      = block;
    memory->block_size = new_chars;
    buffer->data       = block;
    buffer->capacity   = new_chars;
    return true;
}

template <typename Format, typename... Args>
inline Format_Error print_formatted_storage(
        Standard_Stream stream,
        Allocator allocator,
        char *stack,
        usize stack_capacity,
        const Format &fmt,
        const Args &...args) noexcept {
    Print_Memory memory{};
    Format_Buffer buffer{};
    if (stack == nullptr) {
        init(&buffer, static_cast<char *>(nullptr), 0);
        memory.allocator = allocator;
    } else {
        init(&buffer, stack, stack_capacity);
        memory.temporary = true;
    }
    buffer.overflow = print_overflow;
    buffer.user     = &memory;

    Format_Error error = format_to(&buffer, fmt, args...);
    if (error != Format_Error::WRITE_FAILED && buffer.data != nullptr && buffer.size > 0) {
        const String_View text = create_string_view(buffer.data, buffer.size);
        const usize written    = write(stream, text);
        if (written != text.size) error = Format_Error::WRITE_FAILED;
    }

    if (memory.spilled) {
        rewind_temporary_storage(memory.mark);
    } else if (memory.block != nullptr) {
        free(memory.allocator, memory.block);
    }

    NOSTD_ASSERT(error == Format_Error::NONE ||
            error == Format_Error::TRUNCATED ||
            error == Format_Error::ALLOCATION_FAILED);
    return error;
}

template <typename Format, typename... Args>
inline Format_Error print_formatted(
        Standard_Stream stream,
        Allocator allocator,
        const Format &fmt,
        const Args &...args) noexcept {
    NOSTD_ASSERT(stream == STDOUT || stream == STDERR);

    if (is_valid(allocator)) {
        return print_formatted_storage(stream, allocator, nullptr, 0, fmt, args...);
    }

    char stack[PRINT_BUFFER_CAPACITY];
    return print_formatted_storage(stream, Allocator{}, stack, PRINT_BUFFER_CAPACITY, fmt, args...);
}

template <typename Format, typename... Args>
    requires (!Is_Same<Remove_CVRef_Type<Format>, Allocator>)
inline Format_Error print_formatted(
        Standard_Stream stream,
        const Format &fmt,
        const Args &...args) noexcept {
    return print_formatted(stream, Allocator{}, fmt, args...);
}

} // namespace detail

template <typename... Args>
inline Format_Error print(Standard_Stream stream, Identity<Format_String<Args...>> fmt, const Args &...args) noexcept {
    return detail::print_formatted(stream, fmt, args...);
}

template <typename... Args>
inline Format_Error print(Identity<Format_String<Args...>> fmt, const Args &...args) noexcept {
    return print(STDOUT, fmt, args...);
}

template <typename... Args>
inline Format_Error print_stderr(Identity<Format_String<Args...>> fmt, const Args &...args) noexcept {
    return print(STDERR, fmt, args...);
}

template <typename... Args>
inline Format_Error println(Standard_Stream stream, Identity<Format_String<Args...>> fmt, const Args &...args) noexcept {
    const Format_Error error = print(stream, fmt, args...);
    if (error == Format_Error::NONE || error == Format_Error::TRUNCATED) {
        write(stream, "\n", 1);
    }
    return error;
}

template <typename... Args>
inline Format_Error println(Identity<Format_String<Args...>> fmt, const Args &...args) noexcept {
    return println(STDOUT, fmt, args...);
}

template <typename... Args>
inline Format_Error println_stderr(Identity<Format_String<Args...>> fmt, const Args &...args) noexcept {
    return println(STDERR, fmt, args...);
}

template <typename... Args>
inline Format_Error print(
        Standard_Stream stream,
        Allocator allocator,
        Identity<Format_String<Args...>> fmt,
        const Args &...args) noexcept {
    NOSTD_ASSERT(is_valid(allocator));
    return detail::print_formatted(stream, allocator, fmt, args...);
}

template <typename... Args>
inline Format_Error print(
        Allocator allocator,
        Identity<Format_String<Args...>> fmt,
        const Args &...args) noexcept {
    return print(STDOUT, allocator, fmt, args...);
}

template <typename... Args>
inline Format_Error print_stderr(
        Allocator allocator,
        Identity<Format_String<Args...>> fmt,
        const Args &...args) noexcept {
    return print(STDERR, allocator, fmt, args...);
}

template <typename... Args>
inline Format_Error println(
        Standard_Stream stream,
        Allocator allocator,
        Identity<Format_String<Args...>> fmt,
        const Args &...args) noexcept {
    const Format_Error error = print(stream, allocator, fmt, args...);
    if (error == Format_Error::NONE || error == Format_Error::TRUNCATED) {
        write(stream, "\n", 1);
    }
    return error;
}

template <typename... Args>
inline Format_Error println(
        Allocator allocator,
        Identity<Format_String<Args...>> fmt,
        const Args &...args) noexcept {
    return println(STDOUT, allocator, fmt, args...);
}

template <typename... Args>
inline Format_Error println_stderr(
        Allocator allocator,
        Identity<Format_String<Args...>> fmt,
        const Args &...args) noexcept {
    return println(STDERR, allocator, fmt, args...);
}

template <typename... Args>
inline Format_Error print(Standard_Stream stream, const Runtime_Format_String &fmt, const Args &...args) noexcept {
    return detail::print_formatted(stream, fmt, args...);
}

template <typename... Args>
inline Format_Error print(const Runtime_Format_String &fmt, const Args &...args) noexcept {
    return print(STDOUT, fmt, args...);
}

template <typename... Args>
inline Format_Error print_stderr(const Runtime_Format_String &fmt, const Args &...args) noexcept {
    return print(STDERR, fmt, args...);
}

template <typename... Args>
inline Format_Error println(Standard_Stream stream, const Runtime_Format_String &fmt, const Args &...args) noexcept {
    const Format_Error error = print(stream, fmt, args...);
    if (error == Format_Error::NONE || error == Format_Error::TRUNCATED) {
        write(stream, "\n", 1);
    }
    return error;
}

template <typename... Args>
inline Format_Error println(const Runtime_Format_String &fmt, const Args &...args) noexcept {
    return println(STDOUT, fmt, args...);
}

template <typename... Args>
inline Format_Error println_stderr(const Runtime_Format_String &fmt, const Args &...args) noexcept {
    return println(STDERR, fmt, args...);
}

template <typename... Args>
inline Format_Error print(
        Standard_Stream stream,
        Allocator allocator,
        const Runtime_Format_String &fmt,
        const Args &...args) noexcept {
    NOSTD_ASSERT(is_valid(allocator));
    return detail::print_formatted(stream, allocator, fmt, args...);
}

template <typename... Args>
inline Format_Error print(
        Allocator allocator,
        const Runtime_Format_String &fmt,
        const Args &...args) noexcept {
    return print(STDOUT, allocator, fmt, args...);
}

template <typename... Args>
inline Format_Error print_stderr(
        Allocator allocator,
        const Runtime_Format_String &fmt,
        const Args &...args) noexcept {
    return print(STDERR, allocator, fmt, args...);
}

template <typename... Args>
inline Format_Error println(
        Standard_Stream stream,
        Allocator allocator,
        const Runtime_Format_String &fmt,
        const Args &...args) noexcept {
    const Format_Error error = print(stream, allocator, fmt, args...);
    if (error == Format_Error::NONE || error == Format_Error::TRUNCATED) {
        write(stream, "\n", 1);
    }
    return error;
}

template <typename... Args>
inline Format_Error println(
        Allocator allocator,
        const Runtime_Format_String &fmt,
        const Args &...args) noexcept {
    return println(STDOUT, allocator, fmt, args...);
}

template <typename... Args>
inline Format_Error println_stderr(
        Allocator allocator,
        const Runtime_Format_String &fmt,
        const Args &...args) noexcept {
    return println(STDERR, allocator, fmt, args...);
}

NOSTD_API void print_utf8(Standard_Stream stream, String_View8 text) noexcept;
NOSTD_API void print_utf16(Standard_Stream stream, String_View16 text) noexcept;
NOSTD_API void print_utf32(Standard_Stream stream, String_View32 text) noexcept;
NOSTD_API void print_wchar(Standard_Stream stream, String_ViewW text) noexcept;

inline void print_utf8(String_View8 text) noexcept {
    print_utf8(STDOUT, text);
}

inline void print_utf16(String_View16 text) noexcept {
    print_utf16(STDOUT, text);
}

inline void print_utf32(String_View32 text) noexcept {
    print_utf32(STDOUT, text);
}

inline void print_wchar(String_ViewW text) noexcept {
    print_wchar(STDOUT, text);
}

// A string literal stays a format string. Any other formattable value prints through format_one.
template <typename T>
concept Is_Directly_Printable =
        Is_Formattable<char, T> &&
        !detail::Is_Character_Array<T>::value;

template <Is_Directly_Printable T>
inline Format_Error print(Standard_Stream stream, const T &value) noexcept {
    constexpr Format_String<T> text{"%"};
    return detail::print_formatted(stream, text, value);
}

template <Is_Directly_Printable T>
inline Format_Error print(const T &value) noexcept {
    return print(STDOUT, value);
}

template <Is_Directly_Printable T>
inline Format_Error print_stderr(const T &value) noexcept {
    return print(STDERR, value);
}

template <Is_Directly_Printable T>
inline Format_Error println(Standard_Stream stream, const T &value) noexcept {
    const Format_Error error = print(stream, value);
    if (error == Format_Error::NONE || error == Format_Error::TRUNCATED) {
        write(stream, "\n", 1);
    }
    return error;
}

template <Is_Directly_Printable T>
inline Format_Error println(const T &value) noexcept {
    return println(STDOUT, value);
}

template <Is_Directly_Printable T>
inline Format_Error println_stderr(const T &value) noexcept {
    return println(STDERR, value);
}

template <Is_Directly_Printable T>
inline Format_Error print(Standard_Stream stream, Allocator allocator, const T &value) noexcept {
    NOSTD_ASSERT(is_valid(allocator));
    constexpr Format_String<T> text{"%"};
    return detail::print_formatted(stream, allocator, text, value);
}

template <Is_Directly_Printable T>
inline Format_Error print(Allocator allocator, const T &value) noexcept {
    return print(STDOUT, allocator, value);
}

template <Is_Directly_Printable T>
inline Format_Error print_stderr(Allocator allocator, const T &value) noexcept {
    return print(STDERR, allocator, value);
}

template <Is_Directly_Printable T>
inline Format_Error println(Standard_Stream stream, Allocator allocator, const T &value) noexcept {
    const Format_Error error = print(stream, allocator, value);
    if (error == Format_Error::NONE || error == Format_Error::TRUNCATED) {
        write(stream, "\n", 1);
    }
    return error;
}

template <Is_Directly_Printable T>
inline Format_Error println(Allocator allocator, const T &value) noexcept {
    return println(STDOUT, allocator, value);
}

template <Is_Directly_Printable T>
inline Format_Error println_stderr(Allocator allocator, const T &value) noexcept {
    return println(STDERR, allocator, value);
}

} // namespace nostd
