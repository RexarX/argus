#pragma once

#include <argus/detail/nostd_types.hpp>

#include <argus/platform.h>
#include <argus/sim/component_pool.hpp>
#include <argus/sim/entity.hpp>
#include <argus/sim/entity_manager.hpp>
#include <argus/lidar.hpp>
#include <argus/math.hpp>
#include <argus/mirror.hpp>
#include <argus/sim/scene/manager.hpp>

#include <nostd/assert.hpp>
#include <nostd/mem/allocator.hpp>
#include <nostd/slice.hpp>

namespace argus::sim {

/// @brief Kind of one sim entity.
/// @details A lidar stores pose, pattern
/// scale, distance, and a pattern. A mirror stores pose and extent. A mesh
/// stores a `Scene_Handle` and a `Mesh_Handle`.
enum class Entity_Type : u8 {
    LIDAR,
    MIRROR,
    MESH,
};

/// @brief Which loaded sim mesh an entity draws its triangles from.
struct Mesh_Ref {
    Scene_Handle scene;
    Mesh_Handle mesh;
};

/// @brief Position and orientation shared by lidar and mirror entities.
struct Pose {
    Float3 position;
    Orientation orientation;
};

/// @brief Inputs of one `add_mesh_entities` call.
struct Mesh_Entity_Desc {
    Scene_Handle scene;
    Mesh_Handle mesh;
};

/// @brief Holds all entity and sim components data.
struct World {
    Entity_Manager entity_manager;
    Component_Pool<Entity_Type> type_pool;
    Component_Pool<Float3> position_pool;
    Component_Pool<Orientation> orientation_pool;
    Component_Pool<f32> scale_pool;
    Component_Pool<f32> distance_pool;
    Component_Pool<Pattern> pattern_pool;
    Component_Pool<Extent> extent_pool;
    Component_Pool<Mesh_Ref> mesh_pool;
};

/// @brief Creates a world with provided allocator.
/// @param allocator The memory resource to use for allocations
/// @return An instance of `World` with initialized members
/// @warning Asserts if `allocator` is invalid.
[[nodiscard]] inline World create_world_with(
    nostd::Allocator allocator = get_default_allocator()) noexcept {
    NOSTD_ASSERT(nostd::is_valid(allocator));
    return {
        .entity_manager   = create_entity_manager_with(allocator),
        .type_pool        = create_component_pool_with<Entity_Type>(allocator),
        .position_pool    = create_component_pool_with<Float3>(allocator),
        .orientation_pool = create_component_pool_with<Orientation>(allocator),
        .scale_pool       = create_component_pool_with<f32>(allocator),
        .distance_pool    = create_component_pool_with<f32>(allocator),
        .pattern_pool     = create_component_pool_with<Pattern>(allocator),
        .extent_pool      = create_component_pool_with<Extent>(allocator),
        .mesh_pool        = create_component_pool_with<Mesh_Ref>(allocator),
    };
}

/// @brief Drops every entity and component.
/// @param world World to clear
/// @warning Asserts if `world` is null.
ARGUS_API bool clear(World* world) noexcept;

/// @brief Releases all world resources.
/// @warning Asserts if the world pointer is null.
ARGUS_API void destroy(World* world) noexcept;

/// @brief Reserves storage for `count` entities.
/// @details Never shrinks.
/// @param world World to modify
/// @param count Number of entity slots to reserve
/// @warning Asserts if `world` is null.
ARGUS_API bool reserve(World* world, usize count) noexcept;

/// @brief Adds a lidar entity.
/// @param world World to modify
/// @param position Sensor position
/// @param orientation Yaw, pitch, and roll in radians
/// @param scale Pattern-angle multiplier
/// @param distance Maximum accepted path length
/// @param pattern Pattern transferred into the world and reset on success
/// @return The new entity
/// @warning Asserts if `world` is null.
[[nodiscard]] ARGUS_API Entity add_lidar_entity(World* world, Float3 position,
                                                Orientation orientation,
                                                f32 scale, f32 distance,
                                                Pattern* pattern) noexcept;

/// @brief Adds a mirror entity.
/// @param world World to modify
/// @param position Mirror center
/// @param orientation Yaw, pitch, and roll in radians
/// @param extent Width and height
/// @return The new entity
/// @warning Asserts if `world` is null.
[[nodiscard]] ARGUS_API Entity add_mirror_entity(World* world, Float3 position,
                                                 Orientation orientation,
                                                 Extent extent) noexcept;

/// @brief Adds a mesh entity that points at a loaded sim mesh.
/// @param world World to modify
/// @param scene Scene that owns the mesh
/// @param mesh Mesh inside `scene`
/// @return The new entity
/// @warning Asserts if `world` is null.
[[nodiscard]] ARGUS_API Entity add_mesh_entity(World* world, Scene_Handle scene,
                                               Mesh_Handle mesh) noexcept;

/// @brief Adds one mesh entity per element of `entities`.
/// @param world World to modify
/// @param entities Mesh descriptions, in creation order
/// @param out Destination for the new entities, `entities.size` long
/// @warning Asserts in next cases:
/// - If `world` is null.
/// - If `out` size is not `entities.size`.
ARGUS_API bool add_mesh_entities(World* world,
                                 nostd::Slice<const Mesh_Entity_Desc> entities,
                                 nostd::Slice<Entity> out) noexcept;

/// @brief Removes `entity` and every component of its type.
/// @param world World to modify
/// @param entity Live entity
/// @warning Asserts in next cases:
/// - If `world` is null.
/// - If `entity` is invalid or not alive.
/// - If `entity` has no `Entity_Type`.
ARGUS_API void remove_entity(World* world, Entity entity) noexcept;

/// @brief Removes every entity in `entities`.
/// @param world World to modify
/// @param entities Live entities. A duplicate asserts
/// @return Number of entities removed
/// @warning Asserts in next cases:
/// - If `world` is null.
/// - If any entity is invalid, not alive, or has no `Entity_Type`.
ARGUS_API usize remove_entities(World* world,
                                nostd::Slice<const Entity> entities) noexcept;

/// @brief Removes `entity` when it is alive.
/// @param world World to modify
/// @param entity Entity to remove. A stale entity is ignored
/// @return `true` when an entity was removed
/// @warning Asserts if `world` is null.
ARGUS_API bool try_remove_entity(World* world, Entity entity) noexcept;

/// @brief Removes each live entity in `entities` and skips the rest.
/// @param world World to modify
/// @param entities Entities to remove. A stale or duplicate entity is skipped
/// @return Number of entities removed
/// @warning Asserts if `world` is null.
ARGUS_API usize
try_remove_entities(World* world, nostd::Slice<const Entity> entities) noexcept;

/// @brief Removes every entity of `type`.
/// @param world World to modify
/// @param type Entity type to remove
/// @return Number of entities removed
/// @warning Asserts in next cases:
/// - If `world` is null.
ARGUS_API usize remove_entities_of_type(World* world,
                                        Entity_Type type) noexcept;

/// @brief Writes the pose of `entity`.
/// @param world World to modify
/// @param entity Live lidar or mirror
/// @param pose Position and orientation to store
/// @warning Asserts in next cases:
/// - If `world` is null.
/// - If `entity` is invalid or not alive.
/// - If `entity` has no position or orientation.
ARGUS_API void set_pose(World* world, Entity entity, Pose pose) noexcept;

/// @brief Writes the pose of `entity` when it has one.
/// @param world World to modify
/// @param entity Entity to update
/// @param pose Position and orientation to store
/// @return `true` when the pose was stored
/// @warning Asserts if `world` is null.
ARGUS_API bool try_set_pose(World* world, Entity entity, Pose pose) noexcept;

/// @brief Checks that `entity` is alive in `world`.
/// @param world World to query
/// @param entity Entity to test
/// @return `true` when `entity` is alive
/// @warning Asserts if `entity` is invalid.
[[nodiscard]] ARGUS_API bool has_entity(const World& world,
                                        Entity entity) noexcept;

/// @brief Kind of `entity`.
/// @param world World to query
/// @param entity Live entity
/// @return The stored kind
/// @warning Asserts in next cases:
/// - If `entity` is invalid or not alive.
/// - If `entity` has no `Entity_Type`.
[[nodiscard]] ARGUS_API Entity_Type get_entity_type(const World& world,
                                                    Entity entity) noexcept;

/// @brief Result of querying a live entity's entity kind.
struct Try_Get_Entity_Type {
    Entity_Type type{};
    bool exists = false;
};

/// @brief Queries the entity kind of an entity when available.
/// @param world World to query
/// @param entity Entity to look up
/// @return The entity kind and whether it exists
[[nodiscard]] ARGUS_API Try_Get_Entity_Type
try_get_entity_type(const World& world, Entity entity) noexcept;

/// @brief Number of live entities.
/// @param world World to query
/// @return Entity count
[[nodiscard]] ARGUS_API usize get_entity_count(const World& world) noexcept;

/// @brief Number of entities of `type`.
/// @param world World to query
/// @param type Kind to count
/// @return Count of that kind
[[nodiscard]] ARGUS_API usize
get_entity_count_of_type(const World& world, Entity_Type type) noexcept;

/// @brief Pose of `entity`.
/// @param world World to query
/// @param entity Live lidar or mirror
/// @return Position and orientation
/// @warning Asserts in next cases:
/// - If `entity` is invalid or not alive.
/// - If `entity` has no position or orientation.
[[nodiscard]] ARGUS_API Pose get_pose(const World& world,
                                      Entity entity) noexcept;

/// @brief Result of querying a live entity's pose.
struct Try_Get_Pose {
    Pose pose{};
    bool exists = false;
};

/// @brief Queries the pose of an entity when available.
/// @param world World to query
/// @param entity Entity to look up
/// @return The pose and whether it exists
[[nodiscard]] ARGUS_API Try_Get_Pose try_get_pose(const World& world,
                                                  Entity entity) noexcept;

/// @brief Writes one `Lidar` per lidar entity.
/// @details Removing a lidar may reorder the output.
/// `Pattern_View` points into `pattern_pool`. A later growth of
/// that pool invalidates the views.
/// @param world World to read
/// @param out Destination, `get_entity_count_of_type` of `LIDAR` long
/// @warning Asserts if `out` size is not the lidar count.
ARGUS_API void fill_lidars(const World& world,
                           nostd::Slice<Lidar> out) noexcept;

/// @brief Writes one `Mirror` per mirror entity.
/// @details Removing a mirror may reorder the output.
/// @param world World to read
/// @param out Destination, `get_entity_count_of_type` of `MIRROR` long
/// @warning Asserts if `out` size is not the mirror count.
ARGUS_API void fill_mirrors(const World& world,
                            nostd::Slice<Mirror> out) noexcept;

}
