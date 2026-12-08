#pragma once

#include <argus/detail/nostd_types.hpp>

#include <argus/platform.h>
#include <nostd/format.hpp>
#include <nostd/string_view.hpp>

namespace argus::log {

enum class Level : u8 { TRACE, DEBUG, INFO, WARN, ERROR_LEVEL, CRITICAL };

[[nodiscard]] constexpr nostd::String_View to_string(Level level) noexcept {
    switch (level) {
        using enum Level;
        case TRACE:
            return "trace";
        case DEBUG:
            return "debug";
        case INFO:
            return "info";
        case WARN:
            return "warn";
        case ERROR_LEVEL:
            return "error";
        case CRITICAL:
            return "critical";
    }
    return "unknown";
}

using Callback = void (*)(Level level, nostd::String_View message) noexcept;

ARGUS_API void set_custom_logger(Callback callback) noexcept;
ARGUS_API void reset_custom_logger() noexcept;
[[nodiscard]] ARGUS_API bool has_custom_logger() noexcept;
[[nodiscard]] ARGUS_API Callback get_custom_logger() noexcept;

ARGUS_API void log(Level level, nostd::String_View message) noexcept;

inline constexpr usize INLINE_BUFFER_SIZE = 256;

template <typename... Args>
inline void log(Level level, nostd::Identity<nostd::Format_String<Args...>> fmt,
                const Args&... args) noexcept {
    auto message = nostd::format(fmt, args...);
    log(level, nostd::to_string_view(message));
    nostd::destroy(&message);
}

#ifndef NDEBUG
inline void trace(nostd::String_View message) noexcept {
    log(Level::TRACE, message);
}

template <typename... Args>
    requires(sizeof...(Args) > 0)
inline void trace(nostd::Identity<nostd::Format_String<Args...>> fmt,
                  const Args&... args) noexcept {
    log(Level::TRACE, fmt, args...);
}

inline void debug(nostd::String_View message) noexcept {
    log(Level::DEBUG, message);
}

template <typename... Args>
    requires(sizeof...(Args) > 0)
inline void debug(nostd::Identity<nostd::Format_String<Args...>> fmt,
                  const Args&... args) noexcept {
    log(Level::DEBUG, fmt, args...);
}

#else
inline void trace(nostd::String_View /*message*/) noexcept {}

template <typename... Args>
inline void trace(const Args&... /*args*/) noexcept {}

inline void debug(nostd::String_View /*message*/) noexcept {}

template <typename... Args>
inline void debug(const Args&... /*args*/) noexcept {}
#endif

inline void info(nostd::String_View message) noexcept {
    log(Level::INFO, message);
}

template <typename... Args>
    requires(sizeof...(Args) > 0)
inline void info(nostd::Identity<nostd::Format_String<Args...>> fmt,
                 const Args&... args) noexcept {
    log(Level::INFO, fmt, args...);
}

inline void warn(nostd::String_View message) noexcept {
    log(Level::WARN, message);
}

template <typename... Args>
    requires(sizeof...(Args) > 0)
inline void warn(nostd::Identity<nostd::Format_String<Args...>> fmt,
                 const Args&... args) noexcept {
    log(Level::WARN, fmt, args...);
}

inline void error(nostd::String_View message) noexcept {
    log(Level::ERROR_LEVEL, message);
}

template <typename... Args>
    requires(sizeof...(Args) > 0)
inline void error(nostd::Identity<nostd::Format_String<Args...>> fmt,
                  const Args&... args) noexcept {
    log(Level::ERROR_LEVEL, fmt, args...);
}

inline void critical(nostd::String_View message) noexcept {
    log(Level::CRITICAL, message);
}

template <typename... Args>
    requires(sizeof...(Args) > 0)
inline void critical(nostd::Identity<nostd::Format_String<Args...>> fmt,
                     const Args&... args) noexcept {
    log(Level::CRITICAL, fmt, args...);
}

}
