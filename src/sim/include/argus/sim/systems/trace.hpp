#pragma once

#include <argus/platform.h>
#include <argus/error.hpp>
#include <argus/sim/instance.hpp>
#include <argus/sim/scene/manager.hpp>

namespace argus::sim {

/// @brief Rebuilds the active scene when it is marked dirty.
/// @details Does nothing when `active` is empty, `instance` is null, or the
/// scene is already built. A failed rebuild leaves the scene dirty.
/// @param scenes Scene manager to modify
/// @param instance Backend instance that creates the acceleration structure
/// @param active Scene to keep current
/// @return Nothing, or the error from `rebuild_trace`
/// @warning Asserts if `scenes` is null.
[[nodiscard]] ARGUS_API auto update_trace(Scene_Manager* scenes,
                                          Instance instance,
                                          Scene_Handle active) noexcept
    -> Result<void>;

}
