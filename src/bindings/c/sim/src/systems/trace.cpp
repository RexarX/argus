#include <argus/sim/systems/trace.h>

#include <binding.hpp>
#include <id_binding.hpp>
#include <argus/sim/id.h>
#include <sim_binding.hpp>

#include <argus/sim/instance.h>
#include <argus/sim/scene/manager.h>
#include <argus/types.h>
#include <argus/error.hpp>
#include <argus/sim/instance.hpp>
#include <argus/sim/scene/manager.hpp>
#include <argus/sim/systems/trace.hpp>

using namespace argus;
using namespace argus::binding;

Argus_Status argus_sim_update_trace(Argus_Scene_Manager* manager,
                                    const Argus_Instance* instance,
                                    Argus_Id active) noexcept {
    if (manager == nullptr) return invalid("Missing scene manager!");
    return status(sim::update_trace(
                      &manager->value,
                      instance == nullptr ? sim::Instance{} : instance->value,
                      from_id<sim::Scene_Handle>(active))
                      .error);
}
