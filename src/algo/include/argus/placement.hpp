#pragma once

#include <argus/detail/nostd_types.hpp>

#include <argus/platform.h>
#include <argus/bound.hpp>
#include <argus/error.hpp>
#include <argus/math.hpp>
#include <argus/optimize.hpp>
#include <argus/target.hpp>
#include <argus/types.hpp>
#include <argus/workspace.hpp>

#include <nostd/slice.hpp>

namespace argus {

#ifdef ARGUS_ENABLE_SIM

/// @brief Triangle geometry used for mount anchors and collision queries.
/// @details Set solid only for watertight, consistently outward oriented meshes
/// without self-intersections. Other meshes are treated as surfaces.
struct Collision_Mesh {
    Mesh_View mesh;
    bool solid = false;
};

/// @brief Shape used to check a device against obstacles and other devices.
enum class Collider_Kind : u8 { AUTOMATIC, BOX, SPHERE, RECTANGLE, MESH };

/// @brief Collision shape in the device frame.
/// @details A box uses half extents, a sphere uses radius, and a rectangle
/// uses XY half extents. Center offsets primitives. A mesh uses local
/// geometry. Automatic mirrors use their current reflective rectangle.
/// Automatic lidars use box dimensions or fit a box to the supplied vertices.
struct Collider {
    Collider_Kind kind = Collider_Kind::AUTOMATIC;
    Float3 center;
    Float3 half_extent;
    f32 radius = 0.0F;
    Collision_Mesh geometry;
};

/// @brief Attaches one point in a device frame to a point on a scene mesh.
/// @details Faces index the obstacle mesh. Fixed mounts use the first face and
/// barycentric weights u, v and 1-u-v. Sliding mounts append parameters to
/// the search vector. Face winding defines the permitted side. A mount takes
/// the place of X/Y/Z search targets. Optional origin bounds are in world
/// coordinates. Aligned angle targets are relative to the mount frame.
struct Surface_Mount {
    usize obstacle = 0;
    nostd::Slice<const u32> faces;
    Float3 attachment;
    Bound origin_bounds[3] = {};
    bool limit_origin[3]   = {};
    f32 u                  = 0.0F;
    f32 v                  = 0.0F;
    bool sliding           = false;
    bool align             = true;
};

/// @brief Optional mount and collider for one device.
struct Placement_Device {
    Subject subject = Subject::LIDAR;
    u32 index       = 0;
    Collider collider;
    const Surface_Mount* mount = nullptr;
};

/// @brief Resolved devices and world rotations for one candidate.
struct Placement_Poses {
    nostd::Slice<const Lidar> lidars;
    nostd::Slice<const Mirror> mirrors;
    nostd::Slice<const Float3x3> lidar_rotations;
    nostd::Slice<const Float3x3> mirror_rotations;
};

/// @brief Application-defined feasibility rule, with an explicit error channel.
/// @details Return the same result for a repeated candidate. The rule runs
/// before tracing and may be called again when publishing the winner.
/// With a search dispatcher, the rule and its user data must allow
/// concurrent calls.
using Placement_Constraint = Result<bool> (*)(const Placement_Poses& poses,
                                              void* user) noexcept;

/// @brief Geometry and optional additional feasibility rule.
struct Placement {
    nostd::Slice<const Placement_Device> devices;
    nostd::Slice<const Collision_Mesh> obstacles;
    Placement_Constraint constraint = nullptr;
    void* user                      = nullptr;
    bool check_collisions           = true;
};

/// @brief Editable limit on one device field. Omitted fields keep their input
/// value. Equal endpoints set an exact value. Free bounds must contain the
/// input value. Mounted XYZ limits constrain the resolved world origin.
struct Placement_Limit {
    Variable variable = Variable::X;
    Bound bound;
};

/// @brief Settings for one device. Use mount == nullptr for free placement.
/// Angles use radians in the world frame, or the mount frame if aligned.
struct Placement_Setting {
    Placement_Device device;
    nostd::Slice<const Placement_Limit> limits;
    /// Initial index within mount->faces for a sliding mount.
    usize initial_face = 0;
};

/// @brief Placement settings and collision geometry for preview or search.
struct Placement_Setup {
    nostd::Slice<const Placement_Setting> settings;
    nostd::Slice<const Collision_Mesh> obstacles;
    Placement_Constraint constraint = nullptr;
    void* user                      = nullptr;
    bool check_collisions           = true;
};

/// @brief Verified barycentric anchor in the environment mesh.
struct Placement_Anchor {
    u32 triangle = 0;
    f32 u        = 0;
    f32 v        = 0;
    bool mounted = false;
};

/// @brief Reason a well-formed candidate was rejected.
enum class Placement_Violation : u8 {
    NONE,
    MOUNT_ORIGIN,
    DEVICE_PARAMETERS,
    CUSTOM_RULE,
    OBSTACLE_COLLISION,
    DEVICE_COLLISION
};

/// @brief Candidate counts and most recent rejection, excluding winner replay.
/// Device indices are flattened with LiDARs first, then mirrors.
/// For a collision, other indexes the obstacle or the second device.
struct Placement_Report {
    usize evaluations             = 0;
    usize feasible                = 0;
    usize collision_rejections    = 0;
    usize verification_scans      = 0;
    Error trace_error             = Error::NONE;
    Placement_Violation violation = Placement_Violation::NONE;
    usize device                  = 0;
    usize other                   = 0;
};

/// @brief Resolves and scores one layout with the same checks as optimization.
/// @details A well-formed rejected layout succeeds with feasible == false.
/// A backend failure is also identified by report->trace_error when supplied.
/// Only a feasible layout updates the device spans and world rotations.
/// Uses targets derived from the supplied settings for this call.
/// @param setup Edited device limits, mounts, and collision geometry
/// @param workspace Scene, initial devices, metric and work buffers
/// @param lidar_rotations Resolved world frames, one per LiDAR
/// @param mirror_rotations Resolved world frames, one per mirror
/// @param report Optional feasibility details
/// @return Candidate feasibility and score or a recoverable error
/// @warning Asserts if workspace is null.
[[nodiscard]] ARGUS_API auto preview_placement(
    const Placement_Setup& setup, Workspace* workspace,
    nostd::Slice<Float3x3> lidar_rotations,
    nostd::Slice<Float3x3> mirror_rotations,
    Placement_Report* report = nullptr) noexcept -> Result<Candidate_Score>;

/// @brief Optimizes the editable setup and publishes only a feasible winner.
/// @details Uses targets derived from the supplied settings for this call.
/// A failed solve preserves device spans and world rotations. Parallel search
/// shares scene and score inputs read-only and uses private evaluation buffers.
/// @param setup Edited device limits, mounts, and collision geometry
/// @param workspace Scene, initial devices, metric and work buffers
/// @param lidar_rotations Winning world frames, one per LiDAR
/// @param mirror_rotations Winning world frames, one per mirror
/// @param options Search controls
/// @param report Optional search counts and rejection details
/// @return Best feasible score or a recoverable error
/// @warning Asserts if workspace is null.
[[nodiscard]] ARGUS_API auto optimize_placement(
    const Placement_Setup& setup, Workspace* workspace,
    nostd::Slice<Float3x3> lidar_rotations,
    nostd::Slice<Float3x3> mirror_rotations,
    const Search_Options& options = {.method = Search_Method::HYBRID},
    Placement_Report* report      = nullptr) noexcept -> Result<f32>;

/// @brief Optimizes the editable setup and also returns winning mount anchors.
/// @details Anchors are in setup order. Entries for unmounted devices are
/// zeroed. All outputs are preserved if the solve fails.
/// @param setup Edited device limits, mounts, and collision geometry
/// @param workspace Scene, initial devices, metric and work buffers
/// @param lidar_rotations Winning world frames, one per LiDAR
/// @param mirror_rotations Winning world frames, one per mirror
/// @param options Search controls
/// @param report Optional search counts and rejection details
/// @param anchors Output, one per setup entry
/// @return Best feasible score or a recoverable error
/// @warning Asserts if workspace is null.
[[nodiscard]] ARGUS_API auto optimize_placement(
    const Placement_Setup& setup, Workspace* workspace,
    nostd::Slice<Float3x3> lidar_rotations,
    nostd::Slice<Float3x3> mirror_rotations, const Search_Options& options,
    Placement_Report* report, nostd::Slice<Placement_Anchor> anchors) noexcept
    -> Result<f32>;

/// @brief Maximizes the workspace score subject to placement constraints.
/// @details Targets precede three unit coordinates per sliding mount, in
/// placement order. These select a face bin, u, and v/(1-u) respectively.
/// The initial vector must satisfy scalar bounds. The device spans and world
/// rotations receive the winner on success. Hits and scratch are work buffers.
/// @param placement Geometry and constraints
/// @param workspace Scene, devices, targets, score terms and scan buffers
/// @param params Initial and winning search parameters
/// @param lidar_rotations Winner's lidar frames, one per lidar
/// @param mirror_rotations Winner's mirror frames, one per mirror
/// @param options Search controls
/// @return Best score or recoverable error
/// @warning Asserts if workspace is null.
[[nodiscard]] ARGUS_API auto optimize_placement(
    const Placement& placement, Workspace* workspace, nostd::Slice<f32> params,
    nostd::Slice<Float3x3> lidar_rotations,
    nostd::Slice<Float3x3> mirror_rotations,
    const Search_Options& options = {}) noexcept -> Result<f32>;

#endif

}
