#pragma once

#include <argus/detail/nostd_types.hpp>

#include <argus/platform.h>
#include <argus/allocator.hpp>
#include <argus/math.hpp>
#include <argus/types.hpp>

#include <nostd/array.hpp>
#include <nostd/assert.hpp>
#include <nostd/math.hpp>
#include <nostd/slice.hpp>

namespace argus {

/// @brief Unit directions in the sensor frame.
/// @details Sensor +Z is forward, +Y is up, and +X is right.
struct Pattern {
    nostd::Array<Float3> directions;
};

/// @brief Creates a pattern with provided allocator.
/// @param resource Memory resource to use for allocations
/// @return Pattern with provided allocator
[[nodiscard]] inline Pattern create_pattern_with(
    nostd::Allocator allocator = get_default_allocator()) noexcept {
    NOSTD_ASSERT(nostd::is_valid(allocator));
    return {
        .directions = {.allocator = allocator},
    };
}

/// @brief Releases the buffers owned by this record.
/// @param value Record to destroy
/// @warning Asserts if `value` is null.
inline void destroy(Pattern* value) noexcept {
    NOSTD_ASSERT(value != nullptr);
    nostd::destroy(&value->directions);
}

/// @brief Read-only view of a pattern.
struct Pattern_View {
    nostd::Slice<const Float3> directions;
};

/// @brief Creates a read-only view of a pattern.
/// @param pattern `Pattern` to view
/// @return Read-only view of `pattern`
[[nodiscard]] inline Pattern_View create_view(const Pattern& pattern) noexcept {
    return {.directions = pattern.directions};
}

/// @brief One lidar.
/// @details `pattern` holds unit directions in the sensor frame. `scale`
/// multiplies the angle between a pattern direction and sensor +Z; `1`
/// leaves the pattern unchanged. `distance` is the maximum accepted path
/// length, in meters. Angles in `orientation` are radians.
struct Lidar {
    Pattern_View pattern;
    Float3 position;
    Orientation orientation;
    f32 scale    = 0.0F;
    f32 distance = 0.0F;
};

/// @brief Writes a uniform angular grid in the sensor frame.
/// @details Column 0 is the left edge (`-fov / 2`) and row 0 is the bottom
/// edge. `fov` and `vertical_fov` are full angles in radians. A zero
/// `vertical_fov` is one scan plane and requires `rows == 1`.
/// @param fov Full horizontal angle
/// @param vertical_fov Full vertical angle
/// @param columns Azimuth samples. At least 1
/// @param rows Elevation samples. At least 1
/// @param pattern Output directions, `columns * rows` long
/// @warning Asserts in next cases:
/// - If `pattern` is null.
/// - If `columns` or `rows` is 0.
/// - If `vertical_fov == 0` and `rows != 1`.
/// - If `columns * rows` overflows.
/// - If `pattern` size is not `columns * rows`.
ARGUS_API void fill_uniform_pattern(f32 fov, f32 vertical_fov, u32 columns,
                                    u32 rows, Pattern* pattern) noexcept;

/// @brief World direction of one pattern sample.
/// @details Applies `lidar.scale`, then `create_rotation_matrix` of the lidar
/// pose.
/// @param lidar Sensor whose pattern and pose to read
/// @param index Sample index in `lidar.pattern`
/// @return Unit world direction
/// @warning Asserts in next cases:
/// - If `index` is outside `lidar.pattern`.
/// - If the pattern sample is not unit length.
[[nodiscard]] inline Float3 get_ray_direction(const Lidar& lidar,
                                              usize index) noexcept {
    NOSTD_ASSERT(index < lidar.pattern.directions.size);
    const Float3& sample = lidar.pattern.directions[index];
    NOSTD_ASSERT(nostd::abs(get_length_squared(sample) - 1.0F) <= 1.0e-4F);

    const Float3x3 frame = create_rotation_matrix(
        lidar.orientation.yaw, lidar.orientation.pitch, lidar.orientation.roll);
    return frame * scale_angle(sample, lidar.scale);
}

}
