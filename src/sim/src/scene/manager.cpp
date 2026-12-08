#include <argus/sim/scene/manager.hpp>

#include <argus/detail/nostd_types.hpp>
#include <argus/error.hpp>
#include <argus/handle.hpp>
#include <argus/import.hpp>
#include <argus/math.hpp>
#include <argus/sim/scene/scene.hpp>
#include <argus/types.hpp>
#include <argus/utils/array.hpp>

#include <nostd/array.hpp>
#include <nostd/assert.hpp>
#include <nostd/checked.hpp>
#include <nostd/mem/allocator.hpp>
#include <nostd/slice.hpp>

namespace argus::sim {

namespace {

[[nodiscard]] Error copy_meshes(Geometry_Scene* output,
                                const Geometry_Scene& input,
                                nostd::Allocator allocator) noexcept {
    if (input.meshes.size > nostd::U32_MAX) {
        return fail(Error::INVALID, "Scene has too many meshes!");
    }
    if (!nostd::try_reserve(&output->meshes, input.meshes.size)) {
        return fail(Error::OUT_OF_MEMORY,
                    "Could not allocate scene mesh slots!");
    }

    for (const argus::Mesh& source : input.meshes) {
        for (const Uint3& triangle : source.triangles) {
            if (triangle.x >= source.vertices.size ||
                triangle.y >= source.vertices.size ||
                triangle.z >= source.vertices.size) {
                return fail(Error::INVALID,
                            "Imported mesh index is out of range!");
            }
        }
        nostd::append(&output->meshes, create_mesh_with(allocator));
        argus::Mesh* mesh = nostd::get_last(&output->meshes);
        if (!nostd::try_reserve(&mesh->vertices, source.vertices.size) ||
            !nostd::try_reserve(&mesh->triangles, source.triangles.size)) {
            return fail(Error::OUT_OF_MEMORY, "Could not copy scene mesh!");
        }
        nostd::append(
            &mesh->vertices,
            nostd::create_slice(source.vertices.data, source.vertices.size));
        nostd::append(
            &mesh->triangles,
            nostd::create_slice(source.triangles.data, source.triangles.size));
    }
    return Error::NONE;
}

[[nodiscard]] Error concatenate(const Geometry_Scene& geometry,
                                argus::Mesh* output) noexcept {
    for (const argus::Mesh& mesh : geometry.meshes) {
        if (mesh.vertices.size > nostd::U32_MAX - output->vertices.size) {
            return fail(Error::INVALID, "Trace scene has too many vertices!");
        }

        usize triangles = 0;
        if (!nostd::try_add(&triangles, output->triangles.size,
                            mesh.triangles.size) ||
            !try_reserve_growing(&output->triangles, triangles) ||
            !try_reserve_growing(&output->vertices,
                                 output->vertices.size + mesh.vertices.size)) {
            return fail(Error::OUT_OF_MEMORY, "Could not allocate trace mesh!");
        }
        const auto base = static_cast<u32>(output->vertices.size);
        nostd::append(
            &output->vertices,
            nostd::create_slice(mesh.vertices.data, mesh.vertices.size));
        for (const Uint3& triangle : mesh.triangles) {
            nostd::append(
                &output->triangles,
                {base + triangle.x, base + triangle.y, base + triangle.z});
        }
    }
    return Error::NONE;
}

void destroy_trace_scene(Trace_Scene* scene) noexcept {
    destroy(scene->accel);
    destroy(&scene->geometry);
    *scene = {};
}

}

auto load_scene(Scene_Manager* manager, const Geometry_Scene& geometry) noexcept
    -> Result<Scene_Handle> {
    NOSTD_ASSERT(manager != nullptr);
    NOSTD_ASSERT(nostd::is_valid(manager->allocator));

    Trace_Scene scene = {
        .geometry = create_geometry_scene_with(manager->allocator),
        .revision = 1,
        .dirty    = true};
    const Error status =
        copy_meshes(&scene.geometry, geometry, manager->allocator);
    if (status != Error::NONE) {
        destroy_trace_scene(&scene);
        return {.error = status};
    }
    scene.mesh_generation     = get_next_generation(manager->mesh_generation);
    const Scene_Handle handle = insert(&manager->scenes, scene);
    if (!is_valid(handle)) {
        destroy_trace_scene(&scene);
        return {.error = fail(Error::OUT_OF_MEMORY,
                              "Could not allocate scene slot!")};
    }
    manager->mesh_generation = scene.mesh_generation;
    return {.value = handle};
}

auto reload_scene(Scene_Manager* manager, Scene_Handle scene,
                  const Geometry_Scene& geometry) noexcept -> Result<void> {
    NOSTD_ASSERT(manager != nullptr);

    Trace_Scene* existing = get(&manager->scenes, scene);
    NOSTD_ASSERT(existing != nullptr);
    auto replacement = create_geometry_scene_with(manager->allocator);
    const Error status =
        copy_meshes(&replacement, geometry, manager->allocator);
    if (status != Error::NONE) {
        destroy(&replacement);
        return {.error = status};
    }
    destroy(&existing->geometry);
    existing->geometry        = replacement;
    existing->revision        = get_next_generation(existing->revision);
    manager->mesh_generation  = get_next_generation(manager->mesh_generation);
    existing->mesh_generation = manager->mesh_generation;
    existing->dirty           = true;
    return {};
}

auto rebuild_trace(Scene_Manager* manager, Instance instance,
                   Scene_Handle scene) noexcept -> Result<void> {
    NOSTD_ASSERT(manager != nullptr);
    NOSTD_ASSERT(is_valid(instance));

    Trace_Scene* slot = get(&manager->scenes, scene);
    NOSTD_ASSERT(slot != nullptr);
    argus::Mesh mesh   = create_mesh_with(manager->allocator);
    const Error status = concatenate(slot->geometry, &mesh);
    if (status != Error::NONE) {
        destroy(&mesh);
        return {.error = status};
    }
    const auto committed = create_scene(instance, create_view(mesh));
    destroy(&mesh);
    if (!is_success(committed)) return {.error = committed.error};

    destroy(slot->accel);
    slot->accel = committed.value;
    slot->dirty = false;
    return {};
}

bool try_unload_scene(Scene_Manager* manager, Scene_Handle scene) noexcept {
    NOSTD_ASSERT(manager != nullptr);

    auto removed = try_remove(&manager->scenes, scene);
    if (!removed.exists) return false;
    destroy_trace_scene(&removed.value);
    return true;
}

void unload_scene(Scene_Manager* manager, Scene_Handle scene) noexcept {
    NOSTD_ASSERT(manager != nullptr);
    const bool removed = try_unload_scene(manager, scene);
    NOSTD_ASSERT(removed);
}

void destroy(Scene_Manager* manager) noexcept {
    NOSTD_ASSERT(manager != nullptr);

    for (auto& slot : manager->scenes.slots) {
        if (slot.occupied) destroy_trace_scene(&slot.value);
    }
    nostd::destroy(&manager->scenes.slots);
    *manager = {};
}

}
