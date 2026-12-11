#ifndef ARGUS_SIM_SCAN_H
#define ARGUS_SIM_SCAN_H

#include <argus/platform.h>
#include <argus/sim/scene/scene.h>
#include <argus/types.h>

#include <stddef.h>
#include <stdint.h>

ARGUS_C_BEGIN

/// @brief Counts lidar rays with overflow checking.
ARGUS_BINDINGS_API Argus_Status argus_sim_get_ray_count(
    const Argus_Lidar* lidars, size_t count, size_t* out) ARGUS_C_NOEXCEPT;

/// @brief Scans lidars in order. Hit count must match the sum of pattern sizes.
/// Nonnull rotation arrays have one frame per corresponding device.
ARGUS_BINDINGS_API Argus_Status argus_sim_cast(
    const Argus_Scene* scene, const Argus_Lidar* lidars, size_t lidar_count,
    const Argus_Mirror* mirrors, size_t mirror_count, uint8_t max_bounces,
    Argus_Hit* hits, size_t hit_count, const Argus_Rotation* lidar_rotations,
    const Argus_Rotation* mirror_rotations) ARGUS_C_NOEXCEPT;

ARGUS_C_END

#endif
