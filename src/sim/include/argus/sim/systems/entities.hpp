#pragma once

#include <argus/detail/nostd_types.hpp>

#include <argus/platform.h>
#include <argus/allocator.hpp>
#include <argus/sim/entity.hpp>
#include <argus/sim/scene/manager.hpp>

#include <nostd/array.hpp>
#include <nostd/assert.hpp>
#include <nostd/mem/allocator.hpp>

namespace argus::sim {

struct World;

/// @brief Entities spawned for the active scene, and the revision they match.
struct Mesh_Sync_State {
    nostd::Array<Entity> spawned;
    Scene_Handle scene;
    u32 revision = 0;
};

/// @brief Creates sync state whose entity list uses `allocator`.
/// @param allocator Resource for `spawned`
/// @return Empty sync state
/// @warning Asserts if `allocator` is invalid.
[[nodiscard]] inline Mesh_Sync_State create_mesh_sync_state_with(
    nostd::Allocator allocator = get_default_allocator()) noexcept {
    NOSTD_ASSERT(nostd::is_valid(allocator));
    return {.spawned = {.allocator = allocator}};
}

/// @brief Removes spawned entities and releases the state buffer.
/// @warning Asserts if the world or state pointer is null.
ARGUS_API void destroy(World* world, Mesh_Sync_State* state) noexcept;

/// @brief Respawns mesh entities when the active scene or its revision changes.
/// @details An empty `active` removes the spawned entities.
/// @param world World to modify
/// @param state Entities spawned for the previous scene
/// @param scenes Scene manager to read
/// @param active Scene whose meshes to spawn
/// @warning Asserts in next cases:
/// - If `world` or `state` is null.
[[nodiscard]] ARGUS_API auto update_mesh_entities(World* world,
                                                  Mesh_Sync_State* state,
                                                  const Scene_Manager& scenes,
                                                  Scene_Handle active) noexcept
    -> Result<void>;

}
