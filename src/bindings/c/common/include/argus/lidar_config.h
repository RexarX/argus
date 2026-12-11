#ifndef ARGUS_LIDAR_CONFIG_H
#define ARGUS_LIDAR_CONFIG_H

#include <argus/platform.h>
#include <argus/types.h>

#include <stddef.h>

ARGUS_C_BEGIN

/// @brief Owned LiDAR preset.
typedef struct Argus_Lidar_Config Argus_Lidar_Config;

/// @brief Owned array of unit sensor-frame ray directions.
typedef struct Argus_Ray_Pattern Argus_Ray_Pattern;

/// @brief Loads a LiDAR preset from a UTF-8 path.
ARGUS_BINDINGS_API Argus_Status argus_load_lidar_config(
    const char* path, Argus_Lidar_Config** out) ARGUS_C_NOEXCEPT;

/// @brief Saves a LiDAR preset to a UTF-8 path.
ARGUS_BINDINGS_API Argus_Status argus_save_lidar_config(
    const Argus_Lidar_Config* config, const char* path) ARGUS_C_NOEXCEPT;

/// @brief Releases a LiDAR preset. Null is a no-op.
ARGUS_BINDINGS_API void argus_destroy_lidar_config(
    Argus_Lidar_Config* config) ARGUS_C_NOEXCEPT;

/// @brief Loads explicit sensor-frame directions from a UTF-8 path.
ARGUS_BINDINGS_API Argus_Status argus_load_ray_pattern(
    const char* path, Argus_Ray_Pattern** out) ARGUS_C_NOEXCEPT;

/// @brief Generates or loads the ray directions specified by a LiDAR preset.
ARGUS_BINDINGS_API Argus_Status argus_create_ray_pattern(
    const Argus_Lidar_Config* config, Argus_Ray_Pattern** out) ARGUS_C_NOEXCEPT;

/// @brief Queries the direction count when out is null. Otherwise copies
/// directions when the provided count is large enough and writes the count
/// used.
ARGUS_BINDINGS_API Argus_Status argus_copy_ray_pattern(
    const Argus_Ray_Pattern* pattern, Argus_Float3* out,
    size_t* count) ARGUS_C_NOEXCEPT;

/// @brief Releases a ray pattern. Null is a no-op.
ARGUS_BINDINGS_API void argus_destroy_ray_pattern(
    Argus_Ray_Pattern* pattern) ARGUS_C_NOEXCEPT;

ARGUS_C_END

#endif
