#include <argus/sim/world.hpp>

#include <argus/sim/component_pool.hpp>
#include <argus/detail/nostd_types.hpp>
#include <argus/sim/entity.hpp>
#include <argus/sim/entity_manager.hpp>
#include <argus/lidar.hpp>
#include <argus/math.hpp>
#include <argus/mirror.hpp>
#include <argus/types.hpp>

#include <nostd/array.hpp>
#include <nostd/assert.hpp>
#include <nostd/math.hpp>
#include <nostd/meta.hpp>
#include <nostd/slice.hpp>

namespace argus::sim {

namespace {

void remove_lidar(World* world, Entity_Index index) noexcept {
    remove_component(&world->position_pool, index);
    remove_component(&world->orientation_pool, index);
    remove_component(&world->scale_pool, index);
    remove_component(&world->distance_pool, index);
    destroy(get_component(&world->pattern_pool, index));
    remove_component(&world->pattern_pool, index);
}

void remove_mirror(World* world, Entity_Index index) noexcept {
    remove_component(&world->position_pool, index);
    remove_component(&world->orientation_pool, index);
    remove_component(&world->extent_pool, index);
}

void remove_mesh(World* world, Entity_Index index) noexcept {
    remove_component(&world->mesh_pool, index);
}

void remove_components(World* world, Entity_Index index,
                       Entity_Type type) noexcept {
    switch (type) {
        using enum Entity_Type;
        case LIDAR:
            remove_lidar(world, index);
            break;
        case MIRROR:
            remove_mirror(world, index);
            break;
        case MESH:
            remove_mesh(world, index);
            break;
    }
    remove_component(&world->type_pool, index);
}

[[nodiscard]] bool has_pose(const World& world, Entity_Index index) noexcept {
    return has_component(world.position_pool, index) &&
           has_component(world.orientation_pool, index);
}

void write_pose(World* world, Entity_Index index, Pose pose) noexcept {
    *get_component(&world->position_pool, index)    = pose.position;
    *get_component(&world->orientation_pool, index) = pose.orientation;
}

[[nodiscard]] usize count_type(const World& world, Entity_Type type) noexcept {
    switch (type) {
        using enum Entity_Type;
        case LIDAR:
            return world.pattern_pool.dense.size;
        case MIRROR:
            return world.extent_pool.dense.size;
        case MESH:
            return world.mesh_pool.dense.size;
    }
    return 0u;
}

}

bool clear(World* world) noexcept {
    NOSTD_ASSERT(world != nullptr);

    if (!clear(&world->entity_manager)) return false;
    for (Pattern& pattern : world->pattern_pool.dense) {
        destroy(&pattern);
    }
    clear(&world->type_pool);
    clear(&world->position_pool);
    clear(&world->orientation_pool);
    clear(&world->scale_pool);
    clear(&world->distance_pool);
    clear(&world->pattern_pool);
    clear(&world->extent_pool);
    clear(&world->mesh_pool);
    return true;
}

void destroy(World* world) noexcept {
    NOSTD_ASSERT(world != nullptr);

    for (Pattern& pattern : world->pattern_pool.dense) {
        destroy(&pattern);
    }
    destroy(&world->type_pool);
    destroy(&world->position_pool);
    destroy(&world->orientation_pool);
    destroy(&world->scale_pool);
    destroy(&world->distance_pool);
    destroy(&world->pattern_pool);
    destroy(&world->extent_pool);
    destroy(&world->mesh_pool);
    destroy(&world->entity_manager);
}

bool reserve(World* world, usize count) noexcept {
    NOSTD_ASSERT(world != nullptr);
    return reserve(&world->entity_manager, count) &&
           reserve(&world->type_pool, count, count) &&
           reserve(&world->position_pool, count, count) &&
           reserve(&world->orientation_pool, count, count) &&
           reserve(&world->scale_pool, count, count) &&
           reserve(&world->distance_pool, count, count) &&
           reserve(&world->pattern_pool, count, count) &&
           reserve(&world->extent_pool, count, count) &&
           reserve(&world->mesh_pool, count, count);
}

namespace {

usize get_required_entity_slots(const Entity_Manager& manager,
                                usize new_count) noexcept {
    const usize recycled = nostd::min(new_count, manager.free_indices.size);
    return static_cast<usize>(manager.next_index) + (new_count - recycled);
}

template <nostd::Is_Trivial_Value T>
bool reserve_components(Component_Pool<T>* pool, usize count,
                        usize slots) noexcept {
    return reserve(pool, pool->dense.size + count, slots);
}

}

Entity add_lidar_entity(World* world, Float3 position, Orientation orientation,
                        f32 scale, f32 distance, Pattern* pattern) noexcept {
    NOSTD_ASSERT(world != nullptr);
    NOSTD_ASSERT(pattern != nullptr);

    const usize slots = get_required_entity_slots(world->entity_manager, 1);
    if (slots > INVALID_ENTITY_INDEX ||
        !reserve_components(&world->type_pool, 1, slots) ||
        !reserve_components(&world->position_pool, 1, slots) ||
        !reserve_components(&world->orientation_pool, 1, slots) ||
        !reserve_components(&world->scale_pool, 1, slots) ||
        !reserve_components(&world->distance_pool, 1, slots) ||
        !reserve_components(&world->pattern_pool, 1, slots)) {
        return INVALID_ENTITY;
    }
    const Entity entity = create_entity(&world->entity_manager);
    if (!is_valid(entity)) return INVALID_ENTITY;
    insert_component(&world->type_pool, entity.index, Entity_Type::LIDAR);
    insert_component(&world->position_pool, entity.index, position);
    insert_component(&world->orientation_pool, entity.index, orientation);
    insert_component(&world->scale_pool, entity.index, scale);
    insert_component(&world->distance_pool, entity.index, distance);
    insert_component(&world->pattern_pool, entity.index, *pattern);
    *pattern = {};
    return entity;
}

Entity add_mirror_entity(World* world, Float3 position, Orientation orientation,
                         Extent extent) noexcept {
    NOSTD_ASSERT(world != nullptr);

    const usize slots = get_required_entity_slots(world->entity_manager, 1);
    if (slots > INVALID_ENTITY_INDEX ||
        !reserve_components(&world->type_pool, 1, slots) ||
        !reserve_components(&world->position_pool, 1, slots) ||
        !reserve_components(&world->orientation_pool, 1, slots) ||
        !reserve_components(&world->extent_pool, 1, slots)) {
        return INVALID_ENTITY;
    }
    const Entity entity = create_entity(&world->entity_manager);
    if (!is_valid(entity)) return INVALID_ENTITY;
    insert_component(&world->type_pool, entity.index, Entity_Type::MIRROR);
    insert_component(&world->position_pool, entity.index, position);
    insert_component(&world->orientation_pool, entity.index, orientation);
    insert_component(&world->extent_pool, entity.index, extent);
    return entity;
}

Entity add_mesh_entity(World* world, Scene_Handle scene,
                       Mesh_Handle mesh) noexcept {
    const Mesh_Entity_Desc desc{.scene = scene, .mesh = mesh};
    Entity entity{};
    return add_mesh_entities(world, {&desc, 1}, {&entity, 1}) ? entity
                                                              : INVALID_ENTITY;
}

bool add_mesh_entities(World* world,
                       nostd::Slice<const Mesh_Entity_Desc> entities,
                       nostd::Slice<Entity> out) noexcept {
    NOSTD_ASSERT(world != nullptr);
    NOSTD_ASSERT(out.size == entities.size);

    const usize slots =
        get_required_entity_slots(world->entity_manager, entities.size);
    if (slots > INVALID_ENTITY_INDEX ||
        !reserve_components(&world->type_pool, entities.size, slots) ||
        !reserve_components(&world->mesh_pool, entities.size, slots) ||
        !create_entities(&world->entity_manager, out)) {
        return false;
    }

    for (usize index = 0; index < entities.size; ++index) {
        insert_component(&world->type_pool, out[index].index,
                         Entity_Type::MESH);
        insert_component(&world->mesh_pool, out[index].index,
                         Mesh_Ref{.scene = entities[index].scene,
                                  .mesh  = entities[index].mesh});
    }
    return true;
}

void remove_entity(World* world, Entity entity) noexcept {
    NOSTD_ASSERT(world != nullptr);
    NOSTD_ASSERT(is_valid(entity));
    NOSTD_ASSERT(has_entity(world->entity_manager, entity));

    const Entity_Type type = get_component(world->type_pool, entity.index);
    remove_components(world, entity.index, type);
    destroy_entity(&world->entity_manager, entity);
}

usize remove_entities(World* world,
                      nostd::Slice<const Entity> entities) noexcept {
    NOSTD_ASSERT(world != nullptr);

    for (const Entity entity : entities) {
        remove_entity(world, entity);
    }
    return entities.size;
}

bool try_remove_entity(World* world, Entity entity) noexcept {
    NOSTD_ASSERT(world != nullptr);
    if (!is_valid(entity) || !has_entity(world->entity_manager, entity) ||
        !has_component(world->type_pool, entity.index)) {
        return false;
    }

    const Entity_Type type = get_component(world->type_pool, entity.index);
    remove_components(world, entity.index, type);
    destroy_entity(&world->entity_manager, entity);
    return true;
}

usize try_remove_entities(World* world,
                          nostd::Slice<const Entity> entities) noexcept {
    NOSTD_ASSERT(world != nullptr);

    usize removed = 0;
    for (const Entity entity : entities) {
        if (try_remove_entity(world, entity)) ++removed;
    }
    return removed;
}

usize remove_entities_of_type(World* world, Entity_Type type) noexcept {
    NOSTD_ASSERT(world != nullptr);

    usize removed = 0;
    for (usize index = world->type_pool.dense.size; index != 0; --index) {
        const usize slot = index - 1;
        if (world->type_pool.dense[slot] != type) continue;
        const Entity_Index entity_index =
            world->type_pool.dense_to_entity[slot];
        remove_entity(world, {.index      = entity_index,
                              .generation = get_entity_generation(
                                  world->entity_manager, entity_index)});
        ++removed;
    }
    return removed;
}

void set_pose(World* world, Entity entity, Pose pose) noexcept {
    NOSTD_ASSERT(world != nullptr);
    NOSTD_ASSERT(is_valid(entity));
    NOSTD_ASSERT(has_entity(world->entity_manager, entity));
    NOSTD_ASSERT(has_pose(*world, entity.index));

    write_pose(world, entity.index, pose);
}

bool try_set_pose(World* world, Entity entity, Pose pose) noexcept {
    NOSTD_ASSERT(world != nullptr);
    if (!is_valid(entity) || !has_entity(world->entity_manager, entity) ||
        !has_pose(*world, entity.index)) {
        return false;
    }

    write_pose(world, entity.index, pose);
    return true;
}

bool has_entity(const World& world, Entity entity) noexcept {
    return has_entity(world.entity_manager, entity);
}

Entity_Type get_entity_type(const World& world, Entity entity) noexcept {
    NOSTD_ASSERT(has_entity(world.entity_manager, entity));
    return get_component(world.type_pool, entity.index);
}

Try_Get_Entity_Type try_get_entity_type(const World& world,
                                        Entity entity) noexcept {
    if (!is_valid(entity) || !has_entity(world, entity) ||
        !has_component(world.type_pool, entity.index)) {
        return {};
    }

    return {.type   = get_component(world.type_pool, entity.index),
            .exists = true};
}

usize get_entity_count(const World& world) noexcept {
    return world.entity_manager.count;
}

usize get_entity_count_of_type(const World& world, Entity_Type type) noexcept {
    return count_type(world, type);
}

Pose get_pose(const World& world, Entity entity) noexcept {
    NOSTD_ASSERT(has_entity(world.entity_manager, entity));
    NOSTD_ASSERT(has_pose(world, entity.index));
    return {
        .position    = get_component(world.position_pool, entity.index),
        .orientation = get_component(world.orientation_pool, entity.index),
    };
}

Try_Get_Pose try_get_pose(const World& world, Entity entity) noexcept {
    if (!is_valid(entity) || !has_entity(world, entity) ||
        !has_pose(world, entity.index)) {
        return {};
    }

    return {.pose = get_pose(world, entity), .exists = true};
}

void fill_lidars(const World& world, nostd::Slice<Lidar> out) noexcept {
    NOSTD_ASSERT(out.size ==
                 get_entity_count_of_type(world, Entity_Type::LIDAR));

    const auto& pool = world.pattern_pool;
    for (usize dense = 0; dense < pool.dense.size; ++dense) {
        const Entity_Index index = pool.dense_to_entity[dense];
        Lidar& lidar             = out[dense];
        lidar.pattern            = create_view(pool.dense[dense]);
        lidar.position           = get_component(world.position_pool, index);
        lidar.orientation        = get_component(world.orientation_pool, index);
        lidar.scale              = get_component(world.scale_pool, index);
        lidar.distance           = get_component(world.distance_pool, index);
    }
}

void fill_mirrors(const World& world, nostd::Slice<Mirror> out) noexcept {
    NOSTD_ASSERT(out.size ==
                 get_entity_count_of_type(world, Entity_Type::MIRROR));

    const auto& pool = world.extent_pool;
    for (usize dense = 0; dense < pool.dense.size; ++dense) {
        const Entity_Index index = pool.dense_to_entity[dense];
        Mirror& mirror           = out[dense];
        mirror.position          = get_component(world.position_pool, index);
        mirror.orientation       = get_component(world.orientation_pool, index);
        mirror.extent            = pool.dense[dense];
    }
}

}
