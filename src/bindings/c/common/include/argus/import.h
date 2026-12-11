#ifndef ARGUS_IMPORT_H
#define ARGUS_IMPORT_H

#include <argus/platform.h>
#include <argus/types.h>

#include <stddef.h>

ARGUS_C_BEGIN

/// @brief Owned imported triangle meshes.
typedef struct Argus_Imported_Geometry Argus_Imported_Geometry;

/// @brief Imports an asset as one merged mesh, which may be empty.
ARGUS_BINDINGS_API Argus_Status argus_import_mesh(
    const char* path, Argus_Imported_Geometry** out) ARGUS_C_NOEXCEPT;

/// @brief Imports an asset as separate meshes. Non-triangle meshes are skipped.
ARGUS_BINDINGS_API Argus_Status argus_import_scene(
    const char* path, Argus_Imported_Geometry** out) ARGUS_C_NOEXCEPT;

/// @brief Counts imported meshes. Returns zero for null.
ARGUS_BINDINGS_API size_t argus_get_imported_mesh_count(
    const Argus_Imported_Geometry* geometry) ARGUS_C_NOEXCEPT;

/// @brief Queries vertex and triangle counts when both arrays are null.
/// Otherwise copies the indexed mesh if both arrays have enough space and
/// writes the counts used.
ARGUS_BINDINGS_API Argus_Status argus_copy_imported_mesh(
    const Argus_Imported_Geometry* geometry, size_t index,
    Argus_Float3* vertices, size_t* vertex_count, Argus_Uint3* triangles,
    size_t* triangle_count) ARGUS_C_NOEXCEPT;

/// @brief Releases all imported meshes. Null is a no-op.
ARGUS_BINDINGS_API void argus_destroy_imported_geometry(
    Argus_Imported_Geometry* geometry) ARGUS_C_NOEXCEPT;

ARGUS_C_END

#endif
