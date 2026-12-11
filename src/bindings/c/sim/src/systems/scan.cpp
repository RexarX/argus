#include <argus/sim/systems/scan.h>

#include <binding.hpp>
#include <id_binding.hpp>
#include <argus/sim/id.h>
#include <sim_binding.hpp>
#include <world_binding.hpp>

#include <argus/sim/scene/manager.h>
#include <argus/sim/world.h>
#include <argus/types.h>
#include <argus/error.hpp>
#include <argus/sim/scene/manager.hpp>
#include <argus/sim/systems/scan.hpp>
#include <argus/sim/world.hpp>
#include <argus/types.hpp>

#include <nostd/math.hpp>
#include <nostd/slice.hpp>
#include <nostd/types.hpp>

#include <cstddef>
#include <cstdint>

using namespace argus;
using namespace argus::binding;

struct Argus_Scan_State {
    argus::sim::Scan_State value;
};

Argus_Status argus_sim_create_scan_state(Argus_Scan_State** out) noexcept {
    auto result = make_handle(out);
    if (result == ARGUS_OK) (*out)->value = sim::create_scan_state_with();
    return result;
}

void argus_sim_destroy_scan_state(Argus_Scan_State* state) noexcept {
    if (state == nullptr) return;
    sim::destroy(&state->value);
    free_record(state);
}

Argus_Status argus_sim_update_scan(const Argus_World* world,
                                   Argus_Scan_State* state,
                                   const Argus_Scene_Manager* manager,
                                   Argus_Id active,
                                   uint8_t max_bounces) noexcept {
    if (world == nullptr || state == nullptr || manager == nullptr ||
        argus_sim_get_entity_count_of_type(world, ARGUS_ENTITY_MIRROR) >
            nostd::U16_MAX) {
        return invalid("Missing scan input or too many mirrors!");
    }
    state->value.max_bounces = max_bounces;
    return status(sim::update_scan(world->value, &state->value, manager->value,
                                   from_id<sim::Scene_Handle>(active))
                      .error);
}

size_t argus_sim_get_scan_hits(const Argus_Scan_State* state, Argus_Hit* out,
                               size_t capacity) noexcept {
    if (state == nullptr) return 0;
    if (out != nullptr) {
        const auto count = nostd::min(capacity, state->value.hits.size);
        copy_to_c(out, nostd::Slice<const Hit>{state->value.hits.data, count});
    }
    return state->value.hits.size;
}
