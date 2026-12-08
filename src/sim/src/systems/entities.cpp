#include <argus/sim/systems/entities.hpp>

#include <argus/allocator.hpp>
#include <argus/detail/nostd_types.hpp>
#include <argus/error.hpp>
#include <argus/sim/scene/manager.hpp>
#include <argus/sim/world.hpp>
#include <argus/utils/array.hpp>

#include <nostd/array.hpp>
#include <nostd/assert.hpp>

namespace argus::sim {

Result<void> update_mesh_entities(World* world, Mesh_Sync_State* state,
                                  const Scene_Manager& scenes,
                                  Scene_Handle active) noexcept {
    NOSTD_ASSERT(world != nullptr);
    NOSTD_ASSERT(state != nullptr);

    const u32 revision = get_scene_revision(scenes, active);
    if (state->scene == active && state->revision == revision) return {};

    const usize count = get_mesh_count(scenes, active);
    nostd::Array<Entity> replacement{.allocator = state->spawned.allocator};
    nostd::Array<Mesh_Entity_Desc> descriptions{.allocator =
                                                    get_default_allocator()};
    if (!try_resize(&replacement, count) || !try_resize(&descriptions, count)) {
        nostd::destroy(&replacement);
        nostd::destroy(&descriptions);
        return {.error = fail(Error::OUT_OF_MEMORY,
                              "Could not allocate mesh entities!")};
    }
    for (u32 index = 0; index < count; ++index) {
        descriptions[index] = {
            .scene = active,
            .mesh  = get_mesh_handle(scenes, active, index),
        };
    }
    const bool created = add_mesh_entities(world, descriptions, replacement);
    nostd::destroy(&descriptions);
    if (!created) {
        nostd::destroy(&replacement);
        return {.error = fail(Error::OUT_OF_MEMORY,
                              "Could not create mesh entities!")};
    }

    try_remove_entities(world, state->spawned);
    nostd::destroy(&state->spawned);
    state->spawned  = replacement;
    state->scene    = active;
    state->revision = revision;
    return {};
}

void destroy(World* world, Mesh_Sync_State* state) noexcept {
    NOSTD_ASSERT(world != nullptr);
    NOSTD_ASSERT(state != nullptr);

    try_remove_entities(world, state->spawned);
    nostd::destroy(&state->spawned);
    *state = {};
}

}
