#pragma once

#include <nostd/detail/diagnostic_format.hpp>
#include <nostd/detail/format_string.hpp>
#include <nostd/meta.hpp>
#include <nostd/platform.hpp>
#include <nostd/source_code_location.hpp>
#include <nostd/types.hpp>

namespace nostd {

// Storage for one formatted panic message, including the trailing '\0'.
constexpr usize PANIC_MESSAGE_CAPACITY = 1024;

// Returns true when the debugger should break and the process should abort.
// message is pointer plus length.
using Panic_Handler = bool (*)(
        const char *message,
        usize message_size,
        const Source_Code_Location &location) noexcept;

NOSTD_API void set_panic_handler(Panic_Handler handler) noexcept;
[[nodiscard]] NOSTD_API Panic_Handler get_panic_handler() noexcept;
NOSTD_API void reset_panic_handler() noexcept;

namespace detail {

// Normal handlers abort. A handler that returns false resumes instead, so this
// is not noreturn: callers keep the code that follows a resumed panic.
NOSTD_API void panic_with_message(
        const char *message,
        usize message_size,
        const Source_Code_Location &location) noexcept;

} // namespace detail

template <typename... Args>
inline void panic(
        Identity<Format_String<Args...>> fmt,
        const Source_Code_Location &location,
        const Args &...args) noexcept {
    if constexpr (sizeof...(Args) == 0) {
        detail::panic_with_message(fmt.data, fmt.size, location);
    } else {
        char storage[PANIC_MESSAGE_CAPACITY];
        const usize size = detail::format_diagnostic_message(
                storage, PANIC_MESSAGE_CAPACITY, {fmt.data, fmt.size}, false, args...);
        detail::panic_with_message(storage, size, location);
    }
}

template <typename... Args>
inline void panic(
        const Runtime_Format_String &fmt,
        const Source_Code_Location &location,
        const Args &...args) noexcept {
    if constexpr (sizeof...(Args) == 0) {
        detail::panic_with_message(fmt.data, fmt.size, location);
    } else {
        char storage[PANIC_MESSAGE_CAPACITY];
        const usize size = detail::format_diagnostic_message(
                storage, PANIC_MESSAGE_CAPACITY, fmt, true, args...);
        detail::panic_with_message(storage, size, location);
    }
}

namespace detail {

template <typename... Args>
inline void invoke_panic(
        const Source_Code_Location &location,
        Identity<Format_String<Args...>> fmt,
        const Args &...args) noexcept {
    panic(fmt, location, args...);
}

template <typename... Args>
inline void invoke_panic(
        const Source_Code_Location &location,
        const Runtime_Format_String &fmt,
        const Args &...args) noexcept {
    panic(fmt, location, args...);
}

} // namespace detail

} // namespace nostd

#define NOSTD_PANIC(...) \
    ::nostd::detail::invoke_panic(::nostd::get_current_source_code_location(), __VA_ARGS__)
