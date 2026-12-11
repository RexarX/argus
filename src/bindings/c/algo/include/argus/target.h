#ifndef ARGUS_TARGET_H
#define ARGUS_TARGET_H

#include <argus/bound.h>
#include <argus/platform.h>
#include <argus/types.h>

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

ARGUS_C_BEGIN

/// @brief Subject of an optimization target.
typedef uint8_t Argus_Subject;
enum { ARGUS_LIDAR, ARGUS_MIRROR };

/// @brief Scalar driven by a target. Angles are in radians.
typedef uint8_t Argus_Variable;
enum {
    ARGUS_X,
    ARGUS_Y,
    ARGUS_Z,
    ARGUS_YAW,
    ARGUS_PITCH,
    ARGUS_ROLL,
    ARGUS_SCALE,
    ARGUS_RANGE,
    ARGUS_WIDTH,
    ARGUS_HEIGHT
};

/// @brief One dimension of a parameter vector.
typedef struct Argus_Target {
    float min, max;
    uint32_t index;
    Argus_Subject subject;
    Argus_Variable variable;
    bool bounded;
} Argus_Target;

/// @brief Validates target fields, indices, and bounds against the device
/// counts.
ARGUS_BINDINGS_API Argus_Status argus_validate_targets(
    const Argus_Target* targets, size_t count, size_t lidar_count,
    size_t mirror_count) ARGUS_C_NOEXCEPT;

/// @brief Copies bounds from count bounded targets.
ARGUS_BINDINGS_API Argus_Status
argus_copy_bounds(const Argus_Target* targets, size_t count,
                       Argus_Bound* out) ARGUS_C_NOEXCEPT;

/// @brief Reads one value per target.
ARGUS_BINDINGS_API Argus_Status argus_read_targets(
    const Argus_Target* targets, size_t count, const Argus_Lidar* lidars,
    size_t lidar_count, const Argus_Mirror* mirrors, size_t mirror_count,
    float* out) ARGUS_C_NOEXCEPT;

/// @brief Updates the selected device fields from count parameter values.
ARGUS_BINDINGS_API Argus_Status argus_apply_targets(
    const Argus_Target* targets, size_t count, Argus_Lidar* lidars,
    size_t lidar_count, Argus_Mirror* mirrors, size_t mirror_count,
    const float* params) ARGUS_C_NOEXCEPT;

ARGUS_C_END

#endif
