#pragma once

#include <argus/platform.h>
#include <argus/allocator.hpp>
#include <argus/device_config.hpp>
#include <argus/error.hpp>
#include <argus/mirror.hpp>

#include <nostd/mem/allocator.hpp>
#include <nostd/string.hpp>
#include <nostd/string_view.hpp>

namespace argus {
/// @brief Owned mirror preset parameters. Release buffers with destroy.
struct Mirror_Config {
    Extent mirror_size;
    Scene_Display display;
    Scene_Collider collider;
};

/// @brief Loads a version 1 mirror preset with absolute asset paths.
/// @param path UTF-8 preset filename
/// @param allocator Allocator for returned buffers
/// @return Owned config or recoverable error
[[nodiscard]] ARGUS_API auto load_mirror_config(
    nostd::String_View path,
    nostd::Allocator allocator = get_default_allocator()) noexcept
    -> Result<Mirror_Config>;

/// @brief Saves a version 1 preset, rebasing assets to the destination.
/// @param config Preset parameters
/// @param path UTF-8 destination filename
/// @return Success or recoverable error
[[nodiscard]] ARGUS_API auto save_mirror_config(
    const Mirror_Config& config, nostd::String_View path) noexcept
    -> Result<void>;

/// @brief Releases config buffers. Null is a no-op.
/// @param config Config to release
ARGUS_API void destroy(Mirror_Config* config) noexcept;
}
