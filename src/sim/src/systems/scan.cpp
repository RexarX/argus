#include <argus/sim/systems/scan.hpp>

#include <argus/detail/nostd_types.hpp>
#include <argus/error.hpp>
#include <argus/sim/scan.hpp>
#include <argus/sim/scene/manager.hpp>
#include <argus/sim/world.hpp>
#include <argus/utils/array.hpp>

#include <nostd/array.hpp>
#include <nostd/assert.hpp>

namespace argus::sim {

auto update_scan(const World& world, Scan_State* state,
                 const Scene_Manager& scenes, Scene_Handle active) noexcept
    -> Result<void> {
    NOSTD_ASSERT(state != nullptr);

    const usize lidar_count =
        get_entity_count_of_type(world, Entity_Type::LIDAR);
    const Scene accel = get_accel(scenes, active);
    if (lidar_count == 0 || !is_valid(accel)) {
        nostd::clear(&state->hits);
        return {};
    }

    if (!try_resize(&state->lidars, lidar_count) ||
        !try_resize(&state->mirrors,
                    get_entity_count_of_type(world, Entity_Type::MIRROR))) {
        nostd::clear(&state->hits);
        return {.error = fail(Error::OUT_OF_MEMORY,
                              "Could not allocate scan inputs!")};
    }

    fill_lidars(world, state->lidars);
    fill_mirrors(world, state->mirrors);
    if (!try_resize(&state->hits, get_ray_count(state->lidars))) {
        nostd::clear(&state->hits);
        return {.error = fail(Error::OUT_OF_MEMORY,
                              "Could not allocate scan hits!")};
    }

    const auto result = cast(accel, state->lidars, state->mirrors,
                             state->max_bounces, state->hits);
    if (!is_success(result)) nostd::clear(&state->hits);
    return result;
}

}
