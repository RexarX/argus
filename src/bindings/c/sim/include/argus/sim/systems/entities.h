#ifndef ARGUS_SIM_SYSTEMS_ENTITIES_H
#define ARGUS_SIM_SYSTEMS_ENTITIES_H

#include <argus/sim/id.h>
#include <argus/platform.h>
#include <argus/sim/scene/manager.h>
#include <argus/sim/world.h>
#include <argus/types.h>

ARGUS_C_BEGIN

/// @brief Tracks entities spawned from the active scene. The world must outlive
/// it.
typedef struct Argus_Mesh_Sync Argus_Mesh_Sync;

/// @brief Starts tracking mesh entities in a world.
ARGUS_BINDINGS_API Argus_Status argus_sim_create_mesh_sync(
    Argus_World* world, Argus_Mesh_Sync** out) ARGUS_C_NOEXCEPT;

/// @brief Removes tracked mesh entities and releases the state.
ARGUS_BINDINGS_API void argus_sim_destroy_mesh_sync(Argus_Mesh_Sync* state)
    ARGUS_C_NOEXCEPT;

/// @brief Refreshes mesh entities for the active scene. An empty ID clears
/// them.
ARGUS_BINDINGS_API Argus_Status argus_sim_update_mesh_entities(
    Argus_Mesh_Sync* state, const Argus_Scene_Manager* manager,
    Argus_Id active) ARGUS_C_NOEXCEPT;

ARGUS_C_END

#endif
