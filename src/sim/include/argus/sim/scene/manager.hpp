#pragma once

#include <argus/detail/nostd_types.hpp>

#include <argus/platform.h>
#include <argus/allocator.hpp>
#include <argus/error.hpp>
#include <argus/sim/handle.hpp>
#include <argus/sim/instance.hpp>
#include <argus/sim/scene/scene.hpp>
#include <argus/sim/slot_map.hpp>
#include <argus/types.hpp>

#include <nostd/assert.hpp>
#include <nostd/mem/allocator.hpp>

namespace argus::sim {

/// @brief Tag for one scene owned by `Scene_Manager`.
struct Loaded_Scene;

/// @brief Identity of one scene owned by the sim scene manager.
/// @details This is not the backend `Scene` acceleration structure.
using Scene_Handle = Handle<Loaded_Scene>;

/// @brief Tag for one tracer mesh inside a loaded sim scene.
struct Mesh;

/// @brief One tracer mesh inside a loaded sim scene.
/// @details `generation` changes when that mesh slot is replaced.
using Mesh_Handle = Handle<Mesh>;

/// @brief Payload of one owned `Scene_Handle`.
/// @details `revision` increases each time the meshes are replaced. `dirty`
/// is set by `load_scene` and cleared by a successful `rebuild_trace`.
struct Trace_Scene {
    Geometry_Scene geometry;
    Scene accel;
    u32 revision                    = 0;
    Slot_Generation mesh_generation = 0;
    bool dirty                      = false;
};

/// @brief Tracer meshes and acceleration structures owned by this manager.
/// @details The manager mints `Scene_Handle` values. Materials, normals, and
/// UVs are not stored. `accel` is the backend `Scene` built by
/// `rebuild_trace`.
struct Scene_Manager {
    nostd::Allocator allocator;
    Slot_Map<Loaded_Scene, Trace_Scene> scenes;
    Slot_Generation mesh_generation = 0;
};

/// @brief Creates an empty manager whose containers use `allocator`.
/// @param allocator Resource for scene slots and mesh arrays
/// @return Empty manager
/// @warning Asserts if `allocator` is invalid.
[[nodiscard]] inline Scene_Manager create_scene_manager_with(
    nostd::Allocator allocator = get_default_allocator()) noexcept {
    NOSTD_ASSERT(nostd::is_valid(allocator));
    return {
        .allocator = allocator,
        .scenes    = {.slots = {.allocator = allocator}},
    };
}

/// @brief Destroys every acceleration structure the manager owns.
/// @param manager Manager to clear
/// @warning Asserts if `manager` is null.
ARGUS_API void destroy(Scene_Manager* manager) noexcept;

/// @brief Copies triangle meshes from `geometry` into a new scene.
/// @details Marks the scene dirty and does not build `accel`.
/// @param manager Manager to modify
/// @param geometry CPU meshes to copy
/// @return The new scene, or `Error::INVALID` when a triangle index is out
/// of range
/// @warning Asserts in next cases:
/// - If `manager` is null.
/// - If the next index would be `INVALID_SLOT_INDEX`.
[[nodiscard]] ARGUS_API auto load_scene(Scene_Manager* manager,
                                        const Geometry_Scene& geometry) noexcept
    -> Result<Scene_Handle>;

/// @brief Replaces the meshes of `scene`.
/// @details Mesh generations bump on replace, so older `Mesh_Handle` values
/// stop matching. Keeps the current acceleration structure until a successful
/// rebuild.
/// @param manager Manager to modify
/// @param scene Live scene handle
/// @param geometry CPU meshes to copy
/// @return Nothing, or `Error::INVALID` when a triangle index is out of range
/// @warning Asserts in next cases:
/// - If `manager` is null.
/// - If `scene` is not loaded.
[[nodiscard]] ARGUS_API auto reload_scene(
    Scene_Manager* manager, Scene_Handle scene,
    const Geometry_Scene& geometry) noexcept -> Result<void>;

/// @brief Destroys `scene`'s acceleration structure and mesh slots.
/// @param manager Manager to modify
/// @param scene Handle whose payload to drop
/// @warning Asserts in next cases:
/// - If `manager` is null.
/// - If `scene` is not loaded.
ARGUS_API void unload_scene(Scene_Manager* manager,
                            Scene_Handle scene) noexcept;

/// @brief Destroys `scene`'s payload when it is loaded.
/// @param manager Manager to modify
/// @param scene Handle whose payload to drop. A stale handle is ignored
/// @return `true` when a payload was dropped
/// @warning Asserts if `manager` is null.
ARGUS_API bool try_unload_scene(Scene_Manager* manager,
                                Scene_Handle scene) noexcept;

/// @brief Rebuilds `scene`'s backend acceleration structure.
/// @details Concatenates the scene's meshes into one `Mesh` and commits it
/// on `instance`. Replaces any previous `accel`. The concatenated mesh is
/// owned by the manager's resource for the call and is not kept after the
/// backend copies it. Clears `dirty` on success.
/// @param manager Manager to modify
/// @param instance Backend instance that creates the acceleration structure
/// @param scene Live scene whose meshes to commit
/// @return Nothing, or a recoverable `Error` from the backend or from an
/// index that does not fit the concatenated mesh
/// @warning Asserts in next cases:
/// - If `manager` is null.
/// - If `instance` is null.
/// - If `scene` is not loaded in `manager`.
[[nodiscard]] ARGUS_API auto rebuild_trace(Scene_Manager* manager,
                                           Instance instance,
                                           Scene_Handle scene) noexcept
    -> Result<void>;

/// @brief Checks that `mesh` names a live mesh in `scene`.
/// @param manager Manager to query
/// @param scene Live scene handle
/// @param mesh Mesh handle inside that scene
/// @return `true` when both handles match a live slot
[[nodiscard]] inline bool has_mesh(const Scene_Manager& manager,
                                   Scene_Handle scene,
                                   Mesh_Handle mesh) noexcept {
    const Trace_Scene* slot = get(manager.scenes, scene);
    return slot != nullptr && is_valid(mesh) &&
           mesh.index < slot->geometry.meshes.size &&
           mesh.generation == slot->mesh_generation;
}

/// @brief Number of mesh slots stored for `scene`.
/// @param manager Manager to query
/// @param scene Live scene handle
/// @return Mesh count, or `0` when `scene` is not loaded
[[nodiscard]] inline usize get_mesh_count(const Scene_Manager& manager,
                                          Scene_Handle scene) noexcept {
    const Trace_Scene* slot = get(manager.scenes, scene);
    if (slot == nullptr) return 0;
    return slot->geometry.meshes.size;
}

/// @brief Handle of mesh `index` inside `scene`.
/// @param manager Manager to query
/// @param scene Live scene handle
/// @param index Position in that scene's mesh array
/// @return The mesh handle
/// @warning Asserts in next cases:
/// - If `scene` is not loaded in `manager`.
/// - If `index` is outside that scene.
[[nodiscard]] inline Mesh_Handle get_mesh_handle(const Scene_Manager& manager,
                                                 Scene_Handle scene,
                                                 u32 index) noexcept {
    const Trace_Scene* slot = get(manager.scenes, scene);
    NOSTD_ASSERT(slot != nullptr);
    NOSTD_ASSERT(index < slot->geometry.meshes.size);
    return {.index = index, .generation = slot->mesh_generation};
}

/// @brief Revision of `scene`, or `0` when it is not loaded.
/// @param manager Manager to query
/// @param scene Scene handle
/// @return The revision stored by the last `load_scene`
[[nodiscard]] inline u32 get_scene_revision(const Scene_Manager& manager,
                                            Scene_Handle scene) noexcept {
    const Trace_Scene* slot = get(manager.scenes, scene);
    if (slot == nullptr) return 0;
    return slot->revision;
}

/// @brief Checks that `scene` needs `rebuild_trace`.
/// @param manager Manager to query
/// @param scene Scene handle
/// @return `true` when the scene is loaded and marked dirty
[[nodiscard]] inline bool is_scene_dirty(const Scene_Manager& manager,
                                         Scene_Handle scene) noexcept {
    const Trace_Scene* slot = get(manager.scenes, scene);
    return slot != nullptr && slot->dirty;
}

/// @brief Acceleration structure of `scene`.
/// @param manager Manager to query
/// @param scene Scene handle
/// @return The committed scene, or a null scene when `scene` is not loaded
/// or has not been rebuilt
[[nodiscard]] inline Scene get_accel(const Scene_Manager& manager,
                                     Scene_Handle scene) noexcept {
    const Trace_Scene* slot = get(manager.scenes, scene);
    if (slot == nullptr) return {};
    return slot->accel;
}

}
