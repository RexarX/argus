#ifndef ARGUS_SIM_WORLD_H
#define ARGUS_SIM_WORLD_H

#include <argus/sim/id.h>
#include <argus/platform.h>
#include <argus/sim/scene/manager.h>
#include <argus/types.h>

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

ARGUS_C_BEGIN

/// @brief Entity and component storage.
typedef struct Argus_World Argus_World;

/// @brief Device position and angles.
typedef struct Argus_Pose {
    Argus_Float3 position;
    Argus_Orientation orientation;
} Argus_Pose;

/// @brief Mesh location within a loaded scene.
typedef struct Argus_Mesh_Ref {
    Argus_Id scene, mesh;
} Argus_Mesh_Ref;

/// @brief Type of world entity.
typedef uint8_t Argus_Entity_Type;
enum { ARGUS_ENTITY_LIDAR, ARGUS_ENTITY_MIRROR, ARGUS_ENTITY_MESH };

/// @brief Creates empty entity storage.
ARGUS_BINDINGS_API Argus_Status argus_sim_create_world(Argus_World** out)
    ARGUS_C_NOEXCEPT;

/// @brief Releases a world after its mesh-sync handles have been destroyed.
ARGUS_BINDINGS_API void argus_sim_destroy_world(Argus_World* world)
    ARGUS_C_NOEXCEPT;

/// @brief Drops all entities.
ARGUS_BINDINGS_API Argus_Status argus_sim_clear_world(Argus_World* world)
    ARGUS_C_NOEXCEPT;

/// @brief Reserves storage for entity_count entities.
ARGUS_BINDINGS_API Argus_Status argus_sim_reserve_world(
    Argus_World* world, size_t entity_count) ARGUS_C_NOEXCEPT;

/// @brief Adds a lidar, copying its pattern.
ARGUS_BINDINGS_API Argus_Status
argus_sim_add_lidar(Argus_World* world, const Argus_Lidar* lidar,
                    Argus_Id* out) ARGUS_C_NOEXCEPT;

/// @brief Adds a mirror.
ARGUS_BINDINGS_API Argus_Status
argus_sim_add_mirror(Argus_World* world, const Argus_Mirror* mirror,
                     Argus_Id* out) ARGUS_C_NOEXCEPT;

/// @brief Adds count mesh entities and writes their IDs in order.
ARGUS_BINDINGS_API Argus_Status
argus_sim_add_meshes(Argus_World* world, const Argus_Mesh_Ref* meshes,
                     size_t count, Argus_Id* out) ARGUS_C_NOEXCEPT;

/// @brief Removes live entities, ignoring stale or duplicate IDs.
ARGUS_BINDINGS_API size_t
argus_sim_remove_entities(Argus_World* world, const Argus_Id* entities,
                          size_t count) ARGUS_C_NOEXCEPT;

/// @brief Removes all entities of the given type.
ARGUS_BINDINGS_API size_t argus_sim_remove_entities_of_type(
    Argus_World* world, Argus_Entity_Type type) ARGUS_C_NOEXCEPT;

/// @brief Updates the pose of a live lidar or mirror.
ARGUS_BINDINGS_API bool argus_sim_set_pose(Argus_World* world, Argus_Id entity,
                                           Argus_Pose pose) ARGUS_C_NOEXCEPT;

/// @brief Reports whether an entity exists. Writes its type when out is
/// supplied.
ARGUS_BINDINGS_API bool argus_sim_get_entity_type(
    const Argus_World* world, Argus_Id entity,
    Argus_Entity_Type* out) ARGUS_C_NOEXCEPT;

/// @brief Queries the pose of a live lidar or mirror.
ARGUS_BINDINGS_API bool argus_sim_get_pose(const Argus_World* world,
                                           Argus_Id entity,
                                           Argus_Pose* out) ARGUS_C_NOEXCEPT;

/// @brief Counts all live entities.
ARGUS_BINDINGS_API size_t argus_sim_get_entity_count(const Argus_World* world)
    ARGUS_C_NOEXCEPT;

/// @brief Counts live entities of the given type.
ARGUS_BINDINGS_API size_t argus_sim_get_entity_count_of_type(
    const Argus_World* world, Argus_Entity_Type type) ARGUS_C_NOEXCEPT;

/// @brief Counts pattern samples in the world.
ARGUS_BINDINGS_API size_t
argus_sim_get_world_ray_count(const Argus_World* world) ARGUS_C_NOEXCEPT;

/// @brief Copies lidars and writes their direction arrays into caller storage.
/// Size both arrays with the world lidar and ray counts.
ARGUS_BINDINGS_API Argus_Status argus_sim_fill_lidars(
    const Argus_World* world, Argus_Lidar* out, size_t count,
    Argus_Float3* directions, size_t ray_count) ARGUS_C_NOEXCEPT;

/// @brief Copies all mirrors in world order. Count must match the mirror count.
ARGUS_BINDINGS_API Argus_Status argus_sim_fill_mirrors(
    const Argus_World* world, Argus_Mirror* out, size_t count) ARGUS_C_NOEXCEPT;

ARGUS_C_END

#endif
