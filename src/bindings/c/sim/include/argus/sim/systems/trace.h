#ifndef ARGUS_SIM_SYSTEMS_TRACE_H
#define ARGUS_SIM_SYSTEMS_TRACE_H

#include <argus/sim/id.h>
#include <argus/platform.h>
#include <argus/sim/instance.h>
#include <argus/sim/scene/manager.h>
#include <argus/types.h>

ARGUS_C_BEGIN

/// @brief Rebuilds the active acceleration structure when dirty.
ARGUS_BINDINGS_API Argus_Status argus_sim_update_trace(
    Argus_Scene_Manager* manager, const Argus_Instance* instance,
    Argus_Id active) ARGUS_C_NOEXCEPT;

ARGUS_C_END

#endif
