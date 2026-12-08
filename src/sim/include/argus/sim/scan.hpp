#pragma once

#include <argus/detail/nostd_types.hpp>

#include <argus/platform.h>
#include <argus/error.hpp>
#include <argus/lidar.hpp>
#include <argus/mirror.hpp>
#include <argus/sim/scene/scene.hpp>

#include <nostd/slice.hpp>

namespace argus::sim {

/// @brief Number of rays `cast` writes for `lidars`.
/// @details Each lidar contributes `pattern.directions.size` rays, in
/// order. Mirrors contribute none.
/// @param lidars Sensors to count
/// @return Sum of the lidar pattern sizes
/// @warning Asserts if the sum overflows.
[[nodiscard]] ARGUS_API usize
get_ray_count(nostd::Slice<const Lidar> lidars) noexcept;

/// @brief Casts every lidar and reflects off every mirror.
/// @details `hits` is one hit per pattern sample, lidars concatenated in
/// span order. A lidar contributes `pattern.directions.size` rays.
/// Directions come from the lidar pose (`create_rotation_matrix`) and
/// `scale_angle`, computed once per lidar. Mirrors are analytic quads, not
/// scene triangles.
/// A mirror closer than the scene is kept. Its front face reflects, up to
/// `max_bounces`, and the reflected ray's origin is offset along the bounce
/// so the quad does not hit itself. The back face occludes: the ray stops
/// and `hit` is false. `distance` is the total path length, so the range
/// budget is shared across bounces. `mirror` on a hit is the index in
/// `mirrors` of the last mirror bounced off when `bounces > 0`. `facing` is
/// the cosine of incidence on a scene hit.
/// @param scene Scene to query
/// @param lidars Sensors to cast. Empty skips the cast
/// @param mirrors Analytic quads. Empty skips reflection
/// @param max_bounces Maximum reflections kept for one ray
/// @param hits Output hits, one per lidar ray
/// @return Nothing, or a recoverable `Error` from the backend
/// @warning Asserts in next cases:
/// - If `scene` is null.
/// - If `mirrors` does not fit in `u16`.
/// - If `hits` size is not `ray_count(lidars)`.
/// - If a pattern sample is not unit length.
[[nodiscard]] ARGUS_API auto cast(Scene scene, nostd::Slice<const Lidar> lidars,
                                  nostd::Slice<const Mirror> mirrors,
                                  u8 max_bounces,
                                  nostd::Slice<Hit> hits) noexcept
    -> Result<void>;

/// @brief Casts with explicit world rotations for lidars and mirrors.
/// @details An empty rotation span uses the corresponding device angles.
/// @param scene Scene to query
/// @param lidars Sensors to cast
/// @param mirrors Reflectors to trace
/// @param max_bounces Maximum reflections per ray
/// @param hits Output hits, one per lidar ray
/// @param lidar_rotations World frames in lidar order
/// @param mirror_rotations World frames in mirror order
/// @return Nothing or a recoverable backend error
/// @warning Asserts under the same conditions as cast, or for nonempty
/// rotation spans of incorrect size.
[[nodiscard]] ARGUS_API auto cast(
    Scene scene, nostd::Slice<const Lidar> lidars,
    nostd::Slice<const Mirror> mirrors, u8 max_bounces, nostd::Slice<Hit> hits,
    nostd::Slice<const Float3x3> lidar_rotations,
    nostd::Slice<const Float3x3> mirror_rotations) noexcept -> Result<void>;

}
