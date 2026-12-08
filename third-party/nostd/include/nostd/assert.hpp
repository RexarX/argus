#pragma once

#include <nostd/compiler.hpp>
#include <nostd/detail/diagnostic_format.hpp>
#include <nostd/detail/format_string.hpp>
#include <nostd/meta.hpp>
#include <nostd/platform.hpp>
#include <nostd/source_code_location.hpp>
#include <nostd/types.hpp>

namespace nostd {

// Storage for one formatted assertion message, including the trailing '\0'.
constexpr usize ASSERTION_MESSAGE_CAPACITY = 1024;

// Returns true when the debugger should break at the failing check.
// expression and message are pointer plus length. A missing message is a null
// pointer and size 0.
using Assertion_Handler = bool (*)(
        const char *expression,
        usize expression_size,
        const char *message,
        usize message_size,
        const Source_Code_Location &location) noexcept;

[[nodiscard]] NOSTD_API bool handle_assertion(
        const char *expression,
        usize expression_size,
        const char *message,
        usize message_size,
        const Source_Code_Location &location) noexcept;

NOSTD_API void set_assertion_handler(Assertion_Handler handler) noexcept;
[[nodiscard]] NOSTD_API Assertion_Handler get_assertion_handler() noexcept;
NOSTD_API void reset_assertion_handler() noexcept;

namespace detail {

template <typename... Args>
[[nodiscard]] usize format_assertion_message(
        char *storage,
        Identity<Format_String<Args...>> fmt,
        const Args &...args) noexcept {
    return format_diagnostic_message(storage, ASSERTION_MESSAGE_CAPACITY, {fmt.data, fmt.size}, false, args...);
}

template <typename... Args>
[[nodiscard]] usize format_assertion_message(
        char *storage,
        const Runtime_Format_String &fmt,
        const Args &...args) noexcept {
    return format_diagnostic_message(storage, ASSERTION_MESSAGE_CAPACITY, fmt, true, args...);
}

} // namespace detail

} // namespace nostd

#define NOSTD_FAIL_ASSERTION(condition, ...)                                               \
    do {                                                                                   \
        const char *_nostd_assertion_message = nullptr;                                    \
        ::nostd::usize _nostd_assertion_size = 0;                                          \
        __VA_OPT__(char _nostd_assertion_storage[::nostd::ASSERTION_MESSAGE_CAPACITY];     \
                   _nostd_assertion_message = _nostd_assertion_storage;                    \
                   _nostd_assertion_size    = ::nostd::detail::format_assertion_message(   \
                           _nostd_assertion_storage, __VA_ARGS__);)                        \
        if (::nostd::handle_assertion(                                                     \
                    #condition, sizeof(#condition) - 1,                                    \
                    _nostd_assertion_message, _nostd_assertion_size,                       \
                    ::nostd::get_current_source_code_location())) {                        \
            NOSTD_DEBUG_BREAK();                                                           \
        }                                                                                  \
    } while (false)

#define NOSTD_VERIFY(condition, ...)                                  \
    do {                                                              \
        if (NOSTD_EXPECT_FALSE(!(condition))) [[unlikely]] {            \
            NOSTD_FAIL_ASSERTION(condition __VA_OPT__(,) __VA_ARGS__); \
        }                                                             \
    } while (false)

#ifdef NOSTD_ENABLE_ASSERTIONS
#if NOSTD_ENABLE_ASSERTIONS
#define NOSTD_ASSERTIONS_ENABLED 1
#else
#define NOSTD_ASSERTIONS_ENABLED 0
#endif
#elif (defined(NOSTD_DEBUG_MODE) && NOSTD_DEBUG_MODE) || !defined(NDEBUG)
#define NOSTD_ASSERTIONS_ENABLED 1
#else
#define NOSTD_ASSERTIONS_ENABLED 0
#endif

#if NOSTD_ASSERTIONS_ENABLED
#define NOSTD_ASSERT NOSTD_VERIFY
#else
#define NOSTD_ASSERT(condition, ...)                                  \
    do {                                                               \
        (void)sizeof(static_cast<bool>(condition));                    \
        if (false) {                                                   \
            NOSTD_FAIL_ASSERTION(condition __VA_OPT__(,) __VA_ARGS__); \
        }                                                              \
    } while (false)
#endif

