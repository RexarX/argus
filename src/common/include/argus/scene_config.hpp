#pragma once

#include <argus/detail/nostd_types.hpp>

#include <argus/platform.h>
#include <argus/allocator.hpp>
#include <argus/error.hpp>
#include <argus/lidar.hpp>
#include <argus/lidar_config.hpp>
#include <argus/math.hpp>
#include <argus/mirror_config.hpp>
#include <argus/types.hpp>

#include <nostd/array.hpp>
#include <nostd/mem/allocator.hpp>
#include <nostd/string.hpp>
#include <nostd/string_view.hpp>

namespace argus {

/// @brief Device types supported by version 1 scene and preset files.
enum class Scene_Device_Kind : u8 { LIDAR, MIRROR };

/// @brief Supported search methods in a scene file.
enum class Scene_Search_Method : u8 {
    HYBRID,
    ADAPTIVE_HYBRID,
    DIFFERENTIAL_EVOLUTION,
    RANDOM
};

/// @brief Persisted search options. A zero worker count means unspecified.
struct Scene_Search {
    Scene_Search_Method method = Scene_Search_Method::HYBRID;
    u64 seed                   = 0;
    usize evaluations          = 256;
    usize population           = 16;
    f32 mutation               = 0.8f;
    f32 crossover              = 0.9f;
    usize batch_size           = 4;
    usize worker_count         = 0;
};

/// @brief Surface coverage grid for scene scoring.
/// @details `dims` is the voxel count on each axis. All-zero dimensions request
/// automatic sizing from the environment bounds. The grid is centered on those
/// bounds. Explicit dimensions must leave one voxel of padding on every side.
struct Scene_Coverage {
    f32 voxel = 0.5F;
    Uint3 dims;
};

/// @brief Owned device config. Kind selects the active record.
struct Scene_Device_Config {
    Scene_Device_Kind kind = Scene_Device_Kind::LIDAR;
    Lidar_Config lidar;
    Mirror_Config mirror;
};

/// @brief Fields recognized in placement bounds.
enum class Scene_Field : u8 {
    X,
    Y,
    Z,
    YAW,
    PITCH,
    ROLL,
    SCAN_ANGLE_SCALE,
    RANGE,
    WIDTH,
    HEIGHT,
    COUNT
};

/// @brief An optional inclusive limit. Equal endpoints pin the field.
struct Scene_Limit {
    f32 min  = 0;
    f32 max  = 0;
    bool set = false;
};

/// @brief Mount on the environment mesh. An empty triangle list means no mount.
/// @details The anchor is A + u(B-A) + v(C-A). Aligned angles remain in the
/// mount frame and attachment is a point in the local device frame.
struct Scene_Mount {
    nostd::Array<u32> triangles;
    u32 triangle = 0;
    f32 u        = 0;
    f32 v        = 0;
    Float3 attachment;
    bool sliding = false;
    bool align   = true;
};

/// @brief Owned scene device, with a scene-local unique ID.
struct Scene_Device {
    nostd::String id;
    Scene_Device_Config config;
    Float3 position;
    Orientation orientation;
    bool optimize                                              = false;
    Scene_Limit bounds[static_cast<usize>(Scene_Field::COUNT)] = {};
    Scene_Mount mount;
};

/// @brief Editable scene file contents. Asset paths are absolute UTF-8.
/// @details Use one owner per record. Destroy the scene when finished.
struct Scene_Config {
    nostd::String environment;
    nostd::Array<Scene_Device> devices;
    Scene_Search search;
    Scene_Coverage coverage;
    bool check_collisions  = true;
    bool environment_solid = false;
    nostd::Allocator allocator;
};

/// @brief Creates an empty editable scene with the supplied allocator.
/// @param allocator Allocator for owned buffers
/// @return Empty scene
[[nodiscard]] ARGUS_API Scene_Config create_scene_config(
    nostd::Allocator allocator = get_default_allocator()) noexcept;

/// @brief Loads a strict version 1 JSON scene.
/// @param path UTF-8 filename
/// @param allocator Allocator for returned data
/// @return Owned scene or recoverable error
[[nodiscard]] ARGUS_API auto load_scene_config(
    nostd::String_View path,
    nostd::Allocator allocator = get_default_allocator()) noexcept
    -> Result<Scene_Config>;

/// @brief Writes a scene through a temporary sibling file and replaces path.
/// @details Asset paths are saved relative to the destination where possible.
/// @param scene Editable scene
/// @param path UTF-8 destination filename
/// @return Success or recoverable error
[[nodiscard]] ARGUS_API auto save_scene_config(const Scene_Config& scene,
                                               nostd::String_View path) noexcept
    -> Result<void>;

/// @brief Loads a version 1 preset and appends an independently owned device.
/// @details The new device has the default pose and placement settings.
/// @param scene Scene receiving the new device
/// @param path UTF-8 preset filename
/// @param id New unique device ID
/// @return Success or recoverable error. A failed import leaves scene intact
[[nodiscard]] ARGUS_API auto import_device_preset(
    Scene_Config* scene, nostd::String_View path,
    nostd::String_View id) noexcept -> Result<void>;

/// @brief Loads version 1 explicit unit directions in the local sensor frame.
/// @param path UTF-8 pattern filename
/// @param allocator Allocator for the returned directions
/// @return Owned pattern or recoverable error
[[nodiscard]] ARGUS_API auto load_ray_pattern(
    nostd::String_View path,
    nostd::Allocator allocator = get_default_allocator()) noexcept
    -> Result<Pattern>;

/// @brief Releases all buffers held by an editable scene.
/// @param scene Scene to release. Null is a no-op
ARGUS_API void destroy(Scene_Config* scene) noexcept;

/// @brief Validates scene data and asset paths without importing geometry.
/// @param scene Editable scene
/// @return Success or recoverable error
[[nodiscard]] ARGUS_API auto validate_scene_config(
    const Scene_Config& scene) noexcept -> Result<void>;

}
