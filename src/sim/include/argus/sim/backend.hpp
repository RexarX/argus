#pragma once

#include <argus/detail/nostd_types.hpp>

#include <argus/platform.h>
#include <argus/error.hpp>

#include <nostd/slice.hpp>
#include <nostd/string_view.hpp>

namespace argus::sim {

/// @brief Ray-tracing implementation selected when an instance is created.
enum class Backend : u8 {
    EMBREE,
    USER_CALLBACK,
    COUNT,  ///< Not a valid backend
};

inline constexpr auto BACKEND_COUNT = static_cast<usize>(Backend::COUNT);

/// @brief Name of a `Backend` enumerator.
/// @param backend Enumerator to convert
/// @return Enumerator name, or `"Unknown"`
[[nodiscard]] constexpr nostd::String_View to_string(Backend backend) noexcept {
    switch (backend) {
        using enum Backend;
        case EMBREE:
            return "EMBREE";
        case USER_CALLBACK:
            return "CALLBACK";
        case COUNT:
            break;
    }
    return "Unknown";
}

/// @brief Backends this binary was linked with.
/// @return Span of compiled backends. Empty if none were linked
[[nodiscard]] ARGUS_API auto compiled_backends() noexcept
    -> nostd::Slice<const Backend>;

/// @brief Backends that can run in this process.
/// @return Span of backends that can run. Empty if none can
[[nodiscard]] ARGUS_API auto available_backends() noexcept
    -> nostd::Slice<const Backend>;

/// @brief Membership in `available_backends()`.
/// @param backend Backend to test
/// @return `true` if `backend` is in `available_backends()`
[[nodiscard]] inline bool available(Backend backend) noexcept {
    return nostd::find_index(available_backends(), backend).found;
}

/// @brief Default backend.
/// @details `USER_CALLBACK` is listed last, so a compiled mesh backend stays
/// ahead of it.
/// @return `available_backends()[0]`, or `Error::UNSUPPORTED` if the span is
/// empty
[[nodiscard]] ARGUS_API auto preferred_backend() noexcept -> Result<Backend>;

}
