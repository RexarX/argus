#include <argus/import.hpp>

#include <argus/allocator.hpp>
#include <argus/detail/nostd_types.hpp>
#include <argus/error.hpp>
#include <argus/math.hpp>
#include <argus/scene_formats.hpp>
#include <argus/types.hpp>
#include <argus/utils/array.hpp>

#include <nostd/array.hpp>
#include <nostd/assert.hpp>
#include <nostd/checked.hpp>
#include <nostd/defer.hpp>
#include <nostd/mem/allocator.hpp>

#include <assimp/cimport.h>
#include <assimp/mesh.h>
#include <assimp/postprocess.h>
#include <assimp/scene.h>

namespace argus {

namespace {

constexpr unsigned int IMPORT_FLAGS =
    aiProcess_Triangulate | aiProcess_JoinIdenticalVertices |
    aiProcess_SortByPType | aiProcess_PreTransformVertices;

[[nodiscard]] bool has_triangles(const aiMesh* mesh) noexcept {
    if (mesh == nullptr || mesh->mVertices == nullptr ||
        mesh->mFaces == nullptr || mesh->mNumVertices == 0) {
        return false;
    }
    const unsigned int kind =
        mesh->mPrimitiveTypes &
        ~static_cast<unsigned int>(aiPrimitiveType_NGONEncodingFlag);
    return kind == aiPrimitiveType_TRIANGLE;
}

[[nodiscard]] Error append_geometry(Mesh* destination,
                                    const aiMesh& source) noexcept {
    if (destination->vertices.size > nostd::U32_MAX - source.mNumVertices) {
        return fail(Error::INVALID, "Mesh has too many vertices!");
    }

    const auto base     = static_cast<u32>(destination->vertices.size);
    usize face_capacity = 0;
    if (!nostd::try_add(&face_capacity, destination->triangles.size,
                        static_cast<usize>(source.mNumFaces)) ||
        !nostd::try_reserve(&destination->triangles, face_capacity) ||
        !try_resize(&destination->vertices,
                    static_cast<usize>(base) + source.mNumVertices)) {
        return fail(Error::OUT_OF_MEMORY, "Could not allocate mesh buffers!");
    }

    for (unsigned int index = 0; index < source.mNumVertices; ++index) {
        const aiVector3D& point             = source.mVertices[index];
        destination->vertices[base + index] = {
            .x = point.x, .y = point.y, .z = point.z};
    }

    for (unsigned int index = 0; index < source.mNumFaces; ++index) {
        const aiFace& polygon = source.mFaces[index];
        if (polygon.mNumIndices != 3 || polygon.mIndices == nullptr) continue;
        const unsigned int i0 = polygon.mIndices[0];
        const unsigned int i1 = polygon.mIndices[1];
        const unsigned int i2 = polygon.mIndices[2];
        if (i0 >= source.mNumVertices || i1 >= source.mNumVertices ||
            i2 >= source.mNumVertices) {
            continue;
        }
        nostd::append(&destination->triangles,
                      {.x = base + i0, .y = base + i1, .z = base + i2});
    }
    return Error::NONE;
}

[[nodiscard]] auto read_file(const char* path) noexcept
    -> Result<const aiScene*> {
    if (!is_supported_scene_path(path)) {
        return {.error = fail(Error::UNSUPPORTED,
                              "Unsupported mesh format '%'.", path)};
    }
    const aiScene* scene = aiImportFile(path, IMPORT_FLAGS);
    if (scene == nullptr) {
        return {.error = fail(Error::INVALID, "Mesh import failed for '%': %",
                              path, aiGetErrorString())};
    }
    return {.value = scene};
}

}

auto import_mesh(const char* path, nostd::Allocator allocator) noexcept
    -> Result<Mesh> {
    NOSTD_ASSERT(path != nullptr);
    NOSTD_ASSERT(nostd::is_valid(allocator));
    const auto result = read_file(path);
    if (!is_success(result)) return {.error = result.error};

    const aiScene& scene = *result.value;
    defer {
        aiReleaseImport(&scene);
    };
    Mesh loaded = create_mesh_with(allocator);
    Error error = Error::NONE;
    for (unsigned int index = 0; index < scene.mNumMeshes; ++index) {
        const aiMesh* mesh = scene.mMeshes[index];
        if (!has_triangles(mesh)) continue;
        error = append_geometry(&loaded, *mesh);
        if (error != Error::NONE) break;
    }
    if (error != Error::NONE) {
        destroy(&loaded);
        return {.error = error};
    }
    return {.value = loaded};
}

auto import_scene(const char* path, nostd::Allocator allocator) noexcept
    -> Result<Geometry_Scene> {
    NOSTD_ASSERT(path != nullptr);
    NOSTD_ASSERT(nostd::is_valid(allocator));
    const auto result = read_file(path);
    if (!is_success(result)) return {.error = result.error};

    const aiScene& scene = *result.value;
    defer {
        aiReleaseImport(&scene);
    };
    Geometry_Scene loaded = create_geometry_scene_with(allocator);
    auto error            = Error::NONE;
    if (!nostd::try_reserve(&loaded.meshes, scene.mNumMeshes)) {
        error =
            fail(Error::OUT_OF_MEMORY, "Could not allocate scene mesh slots!");
    } else {
        for (unsigned int index = 0; index < scene.mNumMeshes; ++index) {
            const aiMesh* mesh = scene.mMeshes[index];
            if (!has_triangles(mesh)) continue;
            nostd::append(&loaded.meshes, create_mesh_with(allocator));
            error = append_geometry(nostd::get_last(&loaded.meshes), *mesh);
            if (error != Error::NONE) break;
        }
    }
    if (error != Error::NONE) {
        destroy(&loaded);
        return {.error = error};
    }
    return {.value = loaded};
}

}
