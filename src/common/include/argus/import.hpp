#pragma once

#include <argus/detail/nostd_types.hpp>

#include <argus/platform.h>
#include <argus/allocator.hpp>
#include <argus/error.hpp>
#include <argus/types.hpp>

#include <nostd/array.hpp>
#include <nostd/assert.hpp>
#include <nostd/mem/allocator.hpp>

namespace argus {

/// @brief Triangle meshes imported from one file.
/// @details Stores positions and triangles.
struct Geometry_Scene {
    nostd::Array<Mesh> meshes;
};

/// @brief Creates an empty geometry scene whose containers use `allocator`.
/// @param allocator Allocator for the mesh vector and each mesh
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

/// @brief Imports each triangle mesh in `path` as its own `Mesh`.
/// @details Triangulates faces, joins identical vertices, and bakes node
/// transforms. Non-triangle meshes are skipped. A file with no triangles
/// succeeds with an empty mesh list.
/// @param path Filesystem path of the asset
/// @param allocator Allocator for the returned containers
/// @return The geometry, or `Error::UNSUPPORTED` when the extension is not
/// supported, or `Error::INVALID` when the file cannot be imported
/// @warning Asserts in next cases:
/// - If `path` is null.
/// - If `allocator` is invalid.
[[nodiscard]] ARGUS_API auto import_scene(
    const char* path,
    nostd::Allocator allocator = get_default_allocator()) noexcept
    -> Result<Geometry_Scene>;

/// @brief Imports every triangle mesh in `path` into one `Mesh`.
/// @details Triangulates faces, joins identical vertices, and bakes node
/// transforms. A file with no triangles succeeds with empty spans.
/// @param path Filesystem path of the asset
/// @param allocator Allocator for the returned vertex and triangle arrays
/// @return The mesh, or `Error::UNSUPPORTED` when the extension is not
/// supported, or `Error::INVALID` when the file cannot be imported
/// @warning Asserts in next cases:
/// - If `path` is null.
/// - If `allocator` is invalid.
[[nodiscard]] ARGUS_API auto import_mesh(
    const char* path,
    nostd::Allocator allocator = get_default_allocator()) noexcept
    -> Result<Mesh>;

}
