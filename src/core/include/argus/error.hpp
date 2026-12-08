#pragma once

#include <argus/detail/nostd_types.hpp>

#include <argus/platform.h>
#include <nostd/format.hpp>
#include <nostd/meta.hpp>
#include <nostd/string_view.hpp>

namespace argus {

enum class Error : u8 {
    NONE,
    UNSUPPORTED,
    OUT_OF_MEMORY,
    INVALID,
};

[[nodiscard]] constexpr nostd::String_View to_string(Error error) noexcept {
    switch (error) {
        using enum Error;
        case NONE:
            return "NONE";
        case UNSUPPORTED:
            return "UNSUPPORTED";
        case OUT_OF_MEMORY:
            return "OUT_OF_MEMORY";
        case INVALID:
            return "INVALID";
    }
    return "Unknown";
}

template <typename T>
struct Result {
    static_assert(nostd::Is_Trivial_Value<T>,
                  "Result payload must support trivial storage.");

    T value     = {};
    Error error = Error::NONE;
};

template <>
struct Result<void> {
    Error error = Error::NONE;
};

template <typename T>
[[nodiscard]] constexpr bool is_success(const Result<T>& result) noexcept {
    return result.error == Error::NONE;
}

[[nodiscard]] ARGUS_API nostd::String_View last_error_message() noexcept;

[[nodiscard]] ARGUS_API Error fail(Error error,
                                   nostd::String_View message) noexcept;

template <typename... Args>
    requires(sizeof...(Args) > 0)
[[nodiscard]] inline Error fail(
    Error error, nostd::Identity<nostd::Format_String<Args...>> fmt,
    const Args&... args) noexcept {
    auto message       = nostd::format(fmt, args...);
    const Error status = fail(error, nostd::to_string_view(message));
    nostd::destroy(&message);
    return status;
}

}
