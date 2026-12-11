#include <argus/sim/systems/entities.h>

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
#include <argus/sim/systems/entities.hpp>
#include <argus/sim/world.hpp>

using namespace argus;
using namespace argus::binding;

struct Argus_Mesh_Sync {
    Argus_World* world = nullptr;
    argus::sim::Mesh_Sync_State value;
};

Argus_Status argus_sim_create_mesh_sync(Argus_World* world,
                                        Argus_Mesh_Sync** out) noexcept {
    if (world == nullptr) return invalid("Missing world!");
    auto result = make_handle(out);
    if (result == ARGUS_OK) {
        (*out)->world = world;
        (*out)->value = sim::create_mesh_sync_state_with();
    }
    return result;
}

void argus_sim_destroy_mesh_sync(Argus_Mesh_Sync* state) noexcept {
    if (state == nullptr) return;
    sim::destroy(&state->world->value, &state->value);
    free_record(state);
}

Argus_Status argus_sim_update_mesh_entities(Argus_Mesh_Sync* state,
                                            const Argus_Scene_Manager* manager,
                                            Argus_Id active) noexcept {
    if (state == nullptr || manager == nullptr) {
        return invalid("Missing mesh sync state or manager!");
    }
    return status(sim::update_mesh_entities(&state->world->value, &state->value,
                                            manager->value,
                                            from_id<sim::Scene_Handle>(active))
                      .error);
}
