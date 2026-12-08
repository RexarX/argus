#pragma once

#include <argus/detail/nostd_types.hpp>
#include <argus/math.hpp>

namespace argus {

/// @brief Camera used to draw one frame.
/// @details `view` and `projection` match `position`, `target`, `up`, and
/// `fov`. `fov` is degrees.
struct Camera {
    Float4x4 view;
    Float4x4 projection;
    Float3 position;
    Float3 target;
    Float3 up;
    f32 fov = 0.0F;
};

}
