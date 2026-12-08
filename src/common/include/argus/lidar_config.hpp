#pragma once
#include <argus/detail/nostd_types.hpp>

#include <argus/platform.h>
#include <argus/allocator.hpp>
#include <argus/device_config.hpp>
#include <argus/error.hpp>
#include <argus/lidar.hpp>

#include <nostd/mem/allocator.hpp>
#include <nostd/string.hpp>
#include <nostd/string_view.hpp>

namespace argus {
/// @brief Uniform scan grid or path to a version 1 ray direction file.
/// @details A nonempty path selects explicit directions. Grid angles are full
/// horizontal and vertical FoV in radians.
struct Scene_Pattern {
    nostd::String path;
    f32 horizontal_fov = 0;
    f32 vertical_fov   = 0;
    u32 columns        = 1;
    u32 rows           = 1;
};

/// @brief Owned lidar preset parameters. Release buffers with destroy.
struct Lidar_Config {
    Scene_Pattern pattern;
    f32 range            = 0;
    f32 scan_angle_scale = 1;
    Scene_Display display;
    Scene_Collider collider;
};

/// @brief Generates a uniform grid or reads the pattern's direction file.
/// @param source Grid parameters or direction file path
/// @param allocator Allocator for the owned pattern
/// @return Owned pattern or recoverable error
[[nodiscard]] ARGUS_API auto create_ray_pattern(
    const Scene_Pattern& source,
    nostd::Allocator allocator = get_default_allocator()) noexcept
    -> Result<Pattern>;

/// @brief Loads a version 1 lidar preset with absolute asset paths.
/// @param path UTF-8 preset filename
/// @param allocator Allocator for returned buffers
/// @return Owned config or recoverable error
[[nodiscard]] ARGUS_API auto load_lidar_config(
    nostd::String_View path,
    nostd::Allocator allocator = get_default_allocator()) noexcept
    -> Result<Lidar_Config>;

/// @brief Saves a version 1 preset, rebasing assets to the destination.
/// @param config Preset parameters
/// @param path UTF-8 destination filename
/// @return Success or recoverable error
[[nodiscard]] ARGUS_API auto save_lidar_config(const Lidar_Config& config,
                                               nostd::String_View path) noexcept
    -> Result<void>;

/// @brief Releases config buffers. Null is a no-op.
/// @param config Config to release
ARGUS_API void destroy(Lidar_Config* config) noexcept;
}
