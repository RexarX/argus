#pragma once

#include <argus/detail/nostd_types.hpp>
#include <argus/math.hpp>
#include <argus/types.hpp>

namespace argus {

/// @brief Width and height of a rectangular mirror, in meters.
struct Extent {
    f32 width  = 0.0F;
    f32 height = 0.0F;
};

/// @brief One rectangular mirror.
/// @details `position` is the center. `orientation` builds the frame
/// (`create_rotation_matrix`): column 0 is the in-plane width axis, column 1
/// is the height axis, and column 2 is the normal. Angles are radians.
struct Mirror {
    Float3 position;
    Orientation orientation;
    Extent extent;
};

}
