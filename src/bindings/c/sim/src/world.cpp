#include <argus/sim/world.h>

#include <binding.hpp>
#include <id_binding.hpp>
#include <sim_binding.hpp>
#include <world_binding.hpp>

#include <argus/sim/id.h>
#include <argus/sim/scene/manager.h>
#include <argus/types.h>
#include <argus/lidar.hpp>
#include <argus/mirror.hpp>
#include <argus/sim/entity.hpp>
#include <argus/sim/handle.hpp>
#include <argus/sim/scene/manager.hpp>
#include <argus/sim/world.hpp>
#include <argus/types.hpp>

#include <nostd/array.hpp>
#include <nostd/defer.hpp>
#include <nostd/types.hpp>

#include <cstddef>

using namespace argus;
using namespace argus::binding;
using argus::sim::Entity;

Argus_Status argus_sim_create_world(Argus_World** out) noexcept {
    const auto result = make_handle(out);
    if (result == ARGUS_OK) (*out)->value = sim::create_world_with();
    return result;
}

void argus_sim_destroy_world(Argus_World* world) noexcept {
    if (world == nullptr) return;
    sim::destroy(&world->value);
    free_record(world);
}

Argus_Status argus_sim_clear_world(Argus_World* world) noexcept {
    if (world == nullptr) return invalid("Missing world!");
    return sim::clear(&world->value) ? ARGUS_OK : out_of_memory();
}

Argus_Status argus_sim_reserve_world(Argus_World* world,
                                     size_t count) noexcept {
    if (world == nullptr || count >= sim::INVALID_ENTITY_INDEX) {
        return invalid("Invalid world or reserve count!");
    }
    return sim::reserve(&world->value, count) ? ARGUS_OK : out_of_memory();
}

Argus_Status argus_sim_add_lidar(Argus_World* world, const Argus_Lidar* lidar,
                                 Argus_Id* out) noexcept {
    if (world == nullptr || lidar == nullptr || out == nullptr) {
        return invalid("Missing lidar or world!");
    }
    Lidar_Input input;
    auto result = copy_lidars(&input, lidar, 1);
    defer {
        destroy(&input);
    };
    if (result == ARGUS_OK) {
        Pattern pattern{.directions = input.directions};
        input.directions    = {};
        const auto& sensor  = input.lidars[0];
        const Entity entity = sim::add_lidar_entity(
            &world->value, sensor.position, sensor.orientation, sensor.scale,
            sensor.distance, &pattern);
        defer {
            destroy(&pattern);
        };
        if (is_valid(entity)) {
            *out = to_id(entity);
        } else {
            result = out_of_memory();
        }
    }
    return result;
}

Argus_Status argus_sim_add_mirror(Argus_World* world,
                                  const Argus_Mirror* mirror,
                                  Argus_Id* out) noexcept {
    if (world == nullptr || mirror == nullptr || out == nullptr) {
        return invalid("Missing mirror or world!");
    }
    const auto sensor = from_c(*mirror);
    const auto entity = sim::add_mirror_entity(
        &world->value, sensor.position, sensor.orientation, sensor.extent);
    if (!is_valid(entity)) return out_of_memory();
    *out = to_id(entity);
    return ARGUS_OK;
}

Argus_Status argus_sim_add_meshes(Argus_World* world,
                                  const Argus_Mesh_Ref* meshes, size_t count,
                                  Argus_Id* out) noexcept {
    if (world == nullptr || !valid_span(meshes, count) ||
        !valid_span(out, count) || count >= sim::INVALID_ENTITY_INDEX) {
        return invalid("Invalid mesh entity arguments!");
    }
    nostd::Array<sim::Mesh_Entity_Desc> input;
    nostd::Array<Entity> output;
    defer {
        nostd::destroy(&input);
        nostd::destroy(&output);
    };
    Argus_Status result = ARGUS_OK;
    if (!allocate(&input, count) || !allocate(&output, count)) {
        result = out_of_memory();
    }
    if (result == ARGUS_OK) {
        for (usize i = 0; i < count; ++i) {
            input[i] = {from_id<sim::Scene_Handle>(meshes[i].scene),
                        from_id<sim::Mesh_Handle>(meshes[i].mesh)};
            if (!is_valid(input[i].scene) || !is_valid(input[i].mesh)) {
                result = invalid("Invalid mesh entity ID!");
                break;
            }
        }
    }
    if (result == ARGUS_OK) {
        if (sim::add_mesh_entities(&world->value, input, output)) {
            for (usize i = 0; i < count; ++i) {
                out[i] = to_id(output[i]);
            }
        } else {
            result = out_of_memory();
        }
    }
    return result;
}

size_t argus_sim_remove_entities(Argus_World* world, const Argus_Id* entities,
                                 size_t count) noexcept {
    if (world == nullptr || !valid_span(entities, count)) return 0;
    usize removed = 0;
    for (usize i = 0; i < count; ++i) {
        removed +=
            sim::try_remove_entity(&world->value, from_id<Entity>(entities[i]));
    }
    return removed;
}

size_t argus_sim_remove_entities_of_type(Argus_World* world,
                                         Argus_Entity_Type type) noexcept {
    if (world == nullptr || type > ARGUS_ENTITY_MESH) return 0;
    return sim::remove_entities_of_type(&world->value,
                                        static_cast<sim::Entity_Type>(type));
}

bool argus_sim_set_pose(Argus_World* world, Argus_Id entity,
                        Argus_Pose pose) noexcept {
    return world != nullptr &&
           sim::try_set_pose(&world->value, from_id<Entity>(entity),
                             {from_c(pose.position), from_c(pose.orientation)});
}

bool argus_sim_get_entity_type(const Argus_World* world, Argus_Id entity,
                               Argus_Entity_Type* out) noexcept {
    if (world == nullptr) return false;
    const auto result =
        sim::try_get_entity_type(world->value, from_id<Entity>(entity));
    if (result.exists && out != nullptr) {
        *out = static_cast<Argus_Entity_Type>(result.type);
    }
    return result.exists;
}

bool argus_sim_get_pose(const Argus_World* world, Argus_Id entity,
                        Argus_Pose* out) noexcept {
    if (world == nullptr || out == nullptr) return false;
    const auto result =
        sim::try_get_pose(world->value, from_id<Entity>(entity));
    if (result.exists) {
        *out = {to_c(result.pose.position), to_c(result.pose.orientation)};
    }
    return result.exists;
}

size_t argus_sim_get_entity_count(const Argus_World* world) noexcept {
    return world == nullptr ? 0 : sim::get_entity_count(world->value);
}

size_t argus_sim_get_entity_count_of_type(const Argus_World* world,
                                          Argus_Entity_Type type) noexcept {
    if (world == nullptr || type > ARGUS_ENTITY_MESH) return 0;
    return sim::get_entity_count_of_type(world->value,
                                         static_cast<sim::Entity_Type>(type));
}

size_t argus_sim_get_world_ray_count(const Argus_World* world) noexcept {
    if (world == nullptr) return 0;
    usize count = 0;
    for (const auto& pattern : world->value.pattern_pool.dense) {
        count += pattern.directions.size;
    }
    return count;
}

Argus_Status argus_sim_fill_lidars(const Argus_World* world, Argus_Lidar* out,
                                   size_t count, Argus_Float3* directions,
                                   size_t ray_count) noexcept {
    if (world == nullptr || !valid_span(out, count) ||
        !valid_span(directions, ray_count) ||
        count !=
            argus_sim_get_entity_count_of_type(world, ARGUS_ENTITY_LIDAR) ||
        ray_count != argus_sim_get_world_ray_count(world)) {
        return invalid("Incorrect world lidar output sizes!");
    }
    nostd::Array<Lidar> lidars;
    if (!allocate(&lidars, count)) return out_of_memory();
    sim::fill_lidars(world->value, lidars);
    usize offset = 0;
    for (usize i = 0; i < count; ++i) {
        const auto& lidar = lidars[i];
        auto* const samples =
            directions == nullptr ? nullptr : directions + offset;
        copy_to_c(samples, lidar.pattern.directions);
        out[i] = {samples,
                  lidar.pattern.directions.size,
                  to_c(lidar.position),
                  to_c(lidar.orientation),
                  lidar.scale,
                  lidar.distance};
        offset += lidar.pattern.directions.size;
    }
    nostd::destroy(&lidars);
    return ARGUS_OK;
}

Argus_Status argus_sim_fill_mirrors(const Argus_World* world, Argus_Mirror* out,
                                    size_t count) noexcept {
    if (world == nullptr || !valid_span(out, count) ||
        count !=
            argus_sim_get_entity_count_of_type(world, ARGUS_ENTITY_MIRROR)) {
        return invalid("Incorrect world mirror output size!");
    }
    nostd::Array<Mirror> mirrors;
    if (!allocate(&mirrors, count)) return out_of_memory();
    sim::fill_mirrors(world->value, mirrors);
    copy_to_c(out, mirrors);
    nostd::destroy(&mirrors);
    return ARGUS_OK;
}
