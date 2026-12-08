#pragma once

#include <nostd/detail/format_string.hpp>
#include <nostd/meta.hpp>
#include <nostd/platform.hpp>
#include <nostd/types.hpp>

namespace nostd {

template <Is_Character Char>
struct Basic_Format_Buffer;

using Format_Buffer = Basic_Format_Buffer<char>;

namespace detail {

struct Diagnostic_Argument {
    const volatile void *value                                     = nullptr;
    void (*write)(Format_Buffer *, const volatile void *) noexcept = nullptr;
};

[[nodiscard]] NOSTD_API usize render_diagnostic_message(
        char *storage,
        usize capacity,
        Runtime_Format_String fmt,
        bool validate,
        const Diagnostic_Argument *arguments,
        usize count) noexcept;

template <typename T>
NOSTD_API void write_diagnostic_scalar(Format_Buffer *buffer, T value) noexcept;

template <Is_Character Char>
NOSTD_API void write_diagnostic_text(
        Format_Buffer *buffer, const volatile Char *text, usize count, bool terminated) noexcept;

struct Diagnostic_Format_Hook {};

template <typename T>
void write_diagnostic_argument(Format_Buffer *buffer, const volatile void *address) noexcept {
    const T &value = *const_cast<const T *>(static_cast<const volatile T *>(address));
    using Value = Remove_CV_Type<T>;
    using Unit  = Remove_CV_Type<Remove_Pointer_Type<Value>>;

    if constexpr (Is_Character<Value>) {
        write_diagnostic_text(buffer, &value, 1, false);
    } else if constexpr (Is_Array<Value> && requires { write_diagnostic_text(buffer, value, 0, false); }) {
        constexpr usize count = sizeof(value) / sizeof(value[0]);
        write_diagnostic_text(buffer, value, count - (value[count - 1] == 0), false);
    } else if constexpr (Is_Pointer<Value> && Is_Character<Unit>) {
        write_diagnostic_text(buffer, value, 0, true);
    } else if constexpr (Is_Signed_Integer<Value>) {
        write_diagnostic_scalar(buffer, static_cast<s64>(value));
    } else if constexpr (Is_Unsigned_Integer<Value>) {
        write_diagnostic_scalar(buffer, static_cast<u64>(value));
    } else if constexpr (Is_Bool<Value> || Is_Floating<Value> ||
                         Is_Same<Value, Format_Error> || Is_Same<Value, decltype(nullptr)>) {
        write_diagnostic_scalar<Value>(buffer, value);
    } else if constexpr ((Is_Pointer<Value> || Is_Array<Value>) &&
                         requires { static_cast<const void *>(value); }) {
        write_diagnostic_scalar(buffer, static_cast<const void *>(value));
    } else if constexpr (Is_Pointer<Value> || Is_Array<Value>) {
        write_diagnostic_scalar(buffer, static_cast<bool>(value));
    } else if constexpr (requires { write_custom_diagnostic(Diagnostic_Format_Hook{}, buffer, value); }) {
        write_custom_diagnostic(Diagnostic_Format_Hook{}, buffer, value);
    } else {
        static_assert(!Is_Same<T, T>,
                      "Include <nostd/format.hpp> and define a format_one overload for this argument type!");
    }
}

template <typename T>
[[nodiscard]] Diagnostic_Argument bind_diagnostic_argument(const T &value) noexcept {
    if constexpr (requires { static_cast<const volatile void *>(__builtin_addressof(value)); }) {
        return {__builtin_addressof(value), write_diagnostic_argument<T>};
    } else {
        // A function reference formats as true via the implicit conversion to bool.
        return {nullptr, [](Format_Buffer *buffer, const volatile void *) noexcept {
            write_diagnostic_scalar(buffer, true);
        }};
    }
}

template <typename... Args>
[[nodiscard]] usize format_diagnostic_message(
        char *storage, usize capacity, Runtime_Format_String fmt, bool validate, const Args &...args) noexcept {
    if constexpr (sizeof...(Args) == 0) {
        return render_diagnostic_message(storage, capacity, fmt, validate, nullptr, 0);
    } else {
        const Diagnostic_Argument arguments[] = {bind_diagnostic_argument(args)...};
        return render_diagnostic_message(storage, capacity, fmt, validate, arguments, sizeof...(Args));
    }
}

} // namespace detail

} // namespace nostd
