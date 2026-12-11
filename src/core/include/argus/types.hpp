#pragma once

#include <argus/detail/nostd_types.hpp>

#include <argus/allocator.hpp>
#include <argus/math.hpp>

#include <nostd/array.hpp>
#include <nostd/assert.hpp>
#include <nostd/mem/allocator.hpp>
#include <nostd/slice.hpp>

namespace argus {

/// @brief Yaw, pitch, and roll in radians.
/// @details Yaw rotates about world +Y, pitch rises toward +Y, and roll
/// twists about forward. YAW 0 and pitch 0 points forward along +Z.
struct Orientation {
    f32 yaw   = 0.0F;
    f32 pitch = 0.0F;
    f32 roll  = 0.0F;
};

[[nodiscard]] constexpr bool operator==(const Orientation& a,
                                        const Orientation& b) noexcept {
    return a.yaw == b.yaw && a.pitch == b.pitch && a.roll == b.roll;
}

/// @brief Owned triangle mesh.
/// @details Vertices stay in the file's coordinate space. Winding is the
/// file's winding after triangulation.
struct Mesh {
    nostd::Array<Float3> vertices;
    nostd::Array<Uint3> triangles;
};

/// @brief Created empty mesh whose containers use `allocator`.
/// @param allocator Allocator for `vertices` and `triangles`
/// @return Empty mesh
/// @warning Asserts if `allocator` is invalid.
[[nodiscard]] inline Mesh create_mesh_with(
    nostd::Allocator allocator = get_default_allocator()) noexcept {
    NOSTD_ASSERT(nostd::is_valid(allocator));
    return {
        .vertices  = {.allocator = allocator},
        .triangles = {.allocator = allocator},
    };
}

/// @brief Releases the buffers owned by this record.
/// @param value Record to destroy
/// @warning Asserts if `value` is null.
inline void destroy(Mesh* value) noexcept {
    NOSTD_ASSERT(value != nullptr);
    nostd::destroy(&value->vertices);
    nostd::destroy(&value->triangles);
}

/// @brief Owned collection of triangle meshes.
/// @details Stores positions and triangles.
struct Geometry_Scene {
    nostd::Array<Mesh> meshes;
};

/// @brief Creates an empty geometry scene whose containers use `allocator`.
/// @param allocator Allocator for the mesh array and each mesh
/// @return Empty scene
/// @warning Asserts if `allocator` is invalid.
[[nodiscard]] inline Geometry_Scene create_geometry_scene_with(
    nostd::Allocator allocator = get_default_allocator()) noexcept {
    NOSTD_ASSERT(nostd::is_valid(allocator));
    return {
        .meshes = {.allocator = allocator},
    };
}

/// @brief Releases the buffers owned by this record.
/// @param value Record to destroy
/// @warning Asserts if `value` is null.
inline void destroy(Geometry_Scene* value) noexcept {
    NOSTD_ASSERT(value != nullptr);
    for (Mesh& mesh : value->meshes) {
        destroy(&mesh);
    }
    nostd::destroy(&value->meshes);
}

/// @brief Read-only view of `Mesh`
struct Mesh_View {
    nostd::Slice<const Float3> vertices;
    nostd::Slice<const Uint3> triangles;
};

/// @brief Creates a read-only view of `Mesh`.
/// @param mesh Owned mesh to view
/// @return `Mesh_View` that provides non-owning access to `mesh`'s vertices and
/// triangles
[[nodiscard]] inline Mesh_View create_view(const Mesh& mesh) noexcept {
    return {.vertices = mesh.vertices, .triangles = mesh.triangles};
}

/// @brief One ray to intersect with a scene.
/// @details `direction` is a unit vector. `max_distance` is the farthest
/// hit accepted along that direction.
struct Ray {
    Float3 origin;
    Float3 direction;
    f32 max_distance = 0.0F;
};

[[nodiscard]] constexpr bool operator==(const Ray& a, const Ray& b) noexcept {
    return a.origin == b.origin && a.direction == b.direction &&
           a.max_distance == b.max_distance;
}

/// @brief Closest intersection of one ray with a scene.
/// @details `hit == false` leaves the other fields unspecified. `distance`
/// is the total path length from the sensor, including earlier bounces.
/// `facing` is the cosine of the incidence angle after the geometric normal
/// is flipped toward the ray. `1` is head-on and `0` is grazing. `primitive`
/// indexes the hit triangle in the committed mesh. `mirror` is the index in
/// the mirror span of the last mirror reflected off, and is meaningful when
/// `bounces > 0`.
struct Hit {
    Float3 position;
    Float3 normal;
    f32 distance  = 0.0F;
    f32 facing    = 0.0F;
    u32 primitive = 0;
    u16 mirror    = 0;
    u8 bounces    = 0;
    bool hit      = false;
};

[[nodiscard]] constexpr bool operator==(const Hit& a, const Hit& b) noexcept {
    return a.position == b.position && a.normal == b.normal &&
           a.distance == b.distance && a.facing == b.facing &&
           a.primitive == b.primitive && a.mirror == b.mirror &&
           a.bounces == b.bounces && a.hit == b.hit;
}

}
