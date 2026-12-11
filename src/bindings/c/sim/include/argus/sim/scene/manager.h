#ifndef ARGUS_SIM_SCENE_MANAGER_H
#define ARGUS_SIM_SCENE_MANAGER_H

#include <argus/sim/id.h>
#include <argus/platform.h>
#include <argus/sim/instance.h>
#include <argus/sim/scene/scene.h>
#include <argus/types.h>

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

ARGUS_C_BEGIN

/// @brief Owns loaded triangle meshes and their acceleration structures.
typedef struct Argus_Scene_Manager Argus_Scene_Manager;

/// @brief Creates an empty scene manager.
ARGUS_BINDINGS_API Argus_Status
argus_sim_create_scene_manager(Argus_Scene_Manager** out) ARGUS_C_NOEXCEPT;

/// @brief Releases the manager and its loaded scenes.
ARGUS_BINDINGS_API void argus_sim_destroy_scene_manager(
    Argus_Scene_Manager* manager) ARGUS_C_NOEXCEPT;

/// @brief Copies the mesh list into a new managed scene.
ARGUS_BINDINGS_API Argus_Status argus_sim_load_scene(
    Argus_Scene_Manager* manager, const Argus_Mesh_View* meshes, size_t count,
    Argus_Id* out) ARGUS_C_NOEXCEPT;

/// @brief Replaces managed geometry and invalidates previous mesh IDs.
ARGUS_BINDINGS_API Argus_Status argus_sim_reload_scene(
    Argus_Scene_Manager* manager, Argus_Id scene, const Argus_Mesh_View* meshes,
    size_t count) ARGUS_C_NOEXCEPT;

/// @brief Unloads a live scene. A stale ID returns false.
ARGUS_BINDINGS_API bool argus_sim_unload_scene(Argus_Scene_Manager* manager,
                                               Argus_Id scene) ARGUS_C_NOEXCEPT;

/// @brief Rebuilds the acceleration structure. Keep the instance alive while it
/// is in use.
ARGUS_BINDINGS_API Argus_Status argus_sim_rebuild_trace(
    Argus_Scene_Manager* manager, const Argus_Instance* instance,
    Argus_Id scene) ARGUS_C_NOEXCEPT;

/// @brief Tests whether a mesh ID is still live.
ARGUS_BINDINGS_API bool argus_sim_has_mesh(const Argus_Scene_Manager* manager,
                                           Argus_Id scene,
                                           Argus_Id mesh) ARGUS_C_NOEXCEPT;

/// @brief Counts meshes in a loaded scene.
ARGUS_BINDINGS_API size_t argus_sim_get_mesh_count(
    const Argus_Scene_Manager* manager, Argus_Id scene) ARGUS_C_NOEXCEPT;

/// @brief Gets a mesh ID by position. Returns an empty ID if out of range.
ARGUS_BINDINGS_API Argus_Id
argus_sim_get_mesh_id(const Argus_Scene_Manager* manager, Argus_Id scene,
                      uint32_t index) ARGUS_C_NOEXCEPT;

/// @brief Returns the revision of a loaded scene, or zero for an unknown scene.
ARGUS_BINDINGS_API uint32_t argus_sim_get_scene_revision(
    const Argus_Scene_Manager* manager, Argus_Id scene) ARGUS_C_NOEXCEPT;

/// @brief Tests whether a loaded scene has pending geometry changes.
ARGUS_BINDINGS_API bool argus_sim_is_scene_dirty(
    const Argus_Scene_Manager* manager, Argus_Id scene) ARGUS_C_NOEXCEPT;

/// @brief References a managed scene's acceleration structure. The reference
/// follows successful rebuilds. Keep the manager alive until the reference is
/// destroyed. Serialize tracing with rebuilds and unloads.
ARGUS_BINDINGS_API Argus_Status
argus_sim_get_accel(const Argus_Scene_Manager* manager, Argus_Id scene,
                    Argus_Scene** out) ARGUS_C_NOEXCEPT;

ARGUS_C_END

#endif
