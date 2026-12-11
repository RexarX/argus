#pragma once
#include <argus/platform.h>
#include <argus/allocator.hpp>
#include <argus/detail/nostd_types.hpp>
#include <argus/error.hpp>
#include <argus/math.hpp>

#include <nostd/mem/allocator.hpp>
#include <nostd/string.hpp>
#include <nostd/string_view.hpp>

namespace argus {

/// @brief Display asset and positive uniform scale, independent of optics.
struct Scene_Display {
    nostd::String path;
    f32 scale = 1;
};

/// @brief Collision shape. Automatic uses the display mesh for a LiDAR
/// housing and the physical rectangle for a mirror.
enum class Scene_Collider_Kind : u8 { AUTOMATIC, BOX, SPHERE, RECTANGLE, MESH };

/// @brief Local collider. Mesh geometry is independent of display scale.
struct Scene_Collider {
    Scene_Collider_Kind kind = Scene_Collider_Kind::AUTOMATIC;
    Float3 center;
    Float3 half_extent;
    f32 radius = 0;
    nostd::String path;
    bool solid = false;
};

}
