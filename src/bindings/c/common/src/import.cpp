#include <argus/import.h>

#include <binding.hpp>

#include <argus/types.h>
#include <argus/allocator.hpp>
#include <argus/error.hpp>
#include <argus/import.hpp>
#include <argus/types.hpp>
#include <argus/utils/array.hpp>

#include <nostd/array.hpp>
#include <nostd/types.hpp>

#include <stddef.h>

using namespace argus;
using namespace argus::binding;

struct Argus_Imported_Geometry {
    Geometry_Scene value;
};

namespace {

Argus_Status adopt_geometry(Argus_Imported_Geometry** out,
                            Geometry_Scene geometry) noexcept {
    *out = allocate_record<Argus_Imported_Geometry>();
    if (*out == nullptr) {
        destroy(&geometry);
        return out_of_memory();
    }
    (*out)->value = geometry;
    return ARGUS_OK;
}

}

Argus_Status argus_import_mesh(const char* path,
                                      Argus_Imported_Geometry** out) noexcept {
    if (out == nullptr) return invalid("Missing imported geometry output!");
    *out = nullptr;
    if (path == nullptr) return invalid("Missing mesh path!");
    auto loaded = import_mesh(path, MIMALLOC_ALLOCATOR);
    if (!is_success(loaded)) return status(loaded.error);
    auto geometry = create_geometry_scene_with(MIMALLOC_ALLOCATOR);
    if (!argus::try_append(&geometry.meshes, loaded.value)) {
        destroy(&loaded.value);
        destroy(&geometry);
        return out_of_memory();
    }
    return adopt_geometry(out, geometry);
}

Argus_Status argus_import_scene(const char* path,
                                       Argus_Imported_Geometry** out) noexcept {
    if (out == nullptr) return invalid("Missing imported geometry output!");
    *out = nullptr;
    if (path == nullptr) return invalid("Missing scene asset path!");
    const auto loaded = import_scene(path, MIMALLOC_ALLOCATOR);
    if (!is_success(loaded)) return status(loaded.error);
    return adopt_geometry(out, loaded.value);
}

size_t argus_get_imported_mesh_count(
    const Argus_Imported_Geometry* geometry) noexcept {
    return geometry == nullptr ? 0u : geometry->value.meshes.size;
}

Argus_Status argus_copy_imported_mesh(
    const Argus_Imported_Geometry* geometry, size_t index,
    Argus_Float3* vertices, size_t* vertex_count, Argus_Uint3* triangles,
    size_t* triangle_count) noexcept {
    if (index >= argus_get_imported_mesh_count(geometry) ||
        vertex_count == nullptr || triangle_count == nullptr) {
        return invalid("Invalid imported mesh index or missing counts!");
    }
    const auto& mesh = geometry->value.meshes[index];
    if (vertices != nullptr || triangles != nullptr) {
        if (*vertex_count < mesh.vertices.size ||
            *triangle_count < mesh.triangles.size ||
            !valid_span(vertices, mesh.vertices.size) ||
            !valid_span(triangles, mesh.triangles.size)) {
            return invalid("Imported mesh output arrays are too short!");
        }
        copy_to_c(vertices, mesh.vertices);
        copy_to_c(triangles, mesh.triangles);
    }
    *vertex_count   = mesh.vertices.size;
    *triangle_count = mesh.triangles.size;
    return ARGUS_OK;
}

void argus_destroy_imported_geometry(
    Argus_Imported_Geometry* geometry) noexcept {
    if (geometry == nullptr) return;
    destroy(&geometry->value);
    free_record(geometry);
}
