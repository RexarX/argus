#include <argus/sim/systems/trace.hpp>

#include <argus/platform.h>
#include <argus/error.hpp>
#include <argus/sim/handle.hpp>
#include <argus/sim/instance.hpp>
#include <argus/sim/scene/manager.hpp>

#include <nostd/assert.hpp>

namespace argus::sim {

auto update_trace(Scene_Manager* scenes, Instance instance,
                  Scene_Handle active) noexcept -> Result<void> {
    NOSTD_ASSERT(scenes != nullptr);

    if (!is_valid(active) || !is_valid(instance) ||
        !is_scene_dirty(*scenes, active)) {
        return {};
    }
    return rebuild_trace(scenes, instance, active);
}

}
