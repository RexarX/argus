#ifndef ARGUS_PLACEMENT_H
#define ARGUS_PLACEMENT_H

#ifdef ARGUS_ENABLE_SIM

#include <argus/bound.h>
#include <argus/optimize.h>
#include <argus/platform.h>
#include <argus/target.h>
#include <argus/types.h>
#include <argus/workspace.h>

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

ARGUS_C_BEGIN

/// @brief Mesh used for mounting or collision checks. Mark solid only for
/// watertight, outward-oriented meshes without self-intersections.
typedef struct Argus_Collision_Mesh {
    Argus_Mesh_View mesh;
    bool solid;
} Argus_Collision_Mesh;

/// @brief Shape used to check a device for collisions.
typedef uint8_t Argus_Collider_Kind;
enum { ARGUS_AUTOMATIC, ARGUS_BOX, ARGUS_SPHERE, ARGUS_RECTANGLE, ARGUS_MESH };

/// @brief Collider in the device frame.
typedef struct Argus_Collider {
    Argus_Collider_Kind kind;
    Argus_Float3 center, half_extent;
    float radius;
    Argus_Collision_Mesh geometry;
} Argus_Collider;

/// @brief Fixed or sliding contact on faces of an obstacle mesh.
typedef struct Argus_Surface_Mount {
    size_t obstacle;
    const uint32_t* faces;
    size_t face_count;
    Argus_Float3 attachment;
    Argus_Bound origin_bounds[3];
    bool limit_origin[3];
    float u, v;
    bool sliding, align;
} Argus_Surface_Mount;

/// @brief Optional mount and collider for one device.
typedef struct Argus_Placement_Device {
    Argus_Subject subject;
    uint32_t index;
    Argus_Collider collider;
    const Argus_Surface_Mount* mount;
} Argus_Placement_Device;

/// @brief Applies a feasibility rule to resolved devices and world frames.
/// Each rotation array has the size of its device array. Views expire on
/// return.
typedef Argus_Status (*Argus_Placement_Constraint)(
    void* user, const Argus_Lidar* lidars, size_t lidar_count,
    const Argus_Mirror* mirrors, size_t mirror_count,
    const Argus_Rotation* lidar_rotations,
    const Argus_Rotation* mirror_rotations, bool* feasible);

/// @brief Inclusive limit on one device field.
typedef struct Argus_Placement_Limit {
    Argus_Variable variable;
    Argus_Bound bound;
} Argus_Placement_Limit;

/// @brief Device-specific limits and initial sliding face index.
typedef struct Argus_Placement_Setting {
    Argus_Placement_Device device;
    const Argus_Placement_Limit* limits;
    size_t limit_count, initial_face;
} Argus_Placement_Setting;

/// @brief Shared geometry and feasibility settings. Enable check_collisions for
/// the native default.
typedef struct Argus_Placement_Setup {
    const Argus_Placement_Setting* settings;
    size_t setting_count;
    const Argus_Collision_Mesh* obstacles;
    size_t obstacle_count;
    Argus_Placement_Constraint constraint;
    void* user;
    bool check_collisions;
} Argus_Placement_Setup;

/// @brief Returns an empty placement setup with collision checks enabled.
ARGUS_BINDINGS_API Argus_Placement_Setup argus_placement_setup(void)
    ARGUS_C_NOEXCEPT;

/// @brief Returns defaults for a surface mount aligned with its face.
ARGUS_BINDINGS_API Argus_Surface_Mount argus_surface_mount(void)
    ARGUS_C_NOEXCEPT;

/// @brief Winning barycentric mount anchor.
typedef struct Argus_Placement_Anchor {
    uint32_t triangle;
    float u, v;
    bool mounted;
} Argus_Placement_Anchor;

/// @brief Evaluation counts and last rejection. Device indices list lidars
/// first.
typedef struct Argus_Placement_Report {
    size_t evaluations, feasible, collision_rejections, verification_scans;
    Argus_Status trace_error;
    uint8_t violation;
    size_t device, other;
} Argus_Placement_Report;
enum {
    ARGUS_NO_VIOLATION,
    ARGUS_MOUNT_ORIGIN,
    ARGUS_DEVICE_PARAMETERS,
    ARGUS_CUSTOM_RULE,
    ARGUS_OBSTACLE_COLLISION,
    ARGUS_DEVICE_COLLISION
};

/// @brief Previews editable placement. Device and frame arrays are updated on
/// feasibility. Each optional frame array must match its device count.
ARGUS_BINDINGS_API Argus_Status argus_preview_placement(
    const Argus_Placement_Setup* setup, const Argus_Problem* problem,
    Argus_Lidar* lidars, size_t lidar_count, Argus_Mirror* mirrors,
    size_t mirror_count, Argus_Rotation* lidar_rotations,
    Argus_Rotation* mirror_rotations, Argus_Candidate_Score* out,
    Argus_Placement_Report* report) ARGUS_C_NOEXCEPT;

/// @brief Searches editable placement. Optional anchors has one entry per
/// setting. Null options select native hybrid defaults.
ARGUS_BINDINGS_API Argus_Status argus_optimize_placement(
    const Argus_Placement_Setup* setup, const Argus_Problem* problem,
    Argus_Lidar* lidars, size_t lidar_count, Argus_Mirror* mirrors,
    size_t mirror_count, Argus_Rotation* lidar_rotations,
    Argus_Rotation* mirror_rotations, const Argus_Search_Options* options,
    float* score, Argus_Placement_Report* report,
    Argus_Placement_Anchor* anchors) ARGUS_C_NOEXCEPT;

/// @brief Searches explicit targets followed by three coordinates per sliding
/// mount. Null options select differential evolution.
ARGUS_BINDINGS_API Argus_Status argus_optimize_placement_params(
    const Argus_Placement_Setup* setup, const Argus_Problem* problem,
    Argus_Lidar* lidars, size_t lidar_count, Argus_Mirror* mirrors,
    size_t mirror_count, float* params, size_t param_count,
    Argus_Rotation* lidar_rotations, Argus_Rotation* mirror_rotations,
    const Argus_Search_Options* options, float* score) ARGUS_C_NOEXCEPT;

ARGUS_C_END

#endif

#endif
