#ifndef ARGUS_SIM_SYSTEMS_SCAN_H
#define ARGUS_SIM_SYSTEMS_SCAN_H

#include <argus/sim/id.h>
#include <argus/platform.h>
#include <argus/sim/scene/manager.h>
#include <argus/sim/world.h>
#include <argus/types.h>

#include <stddef.h>
#include <stdint.h>

ARGUS_C_BEGIN

/// @brief Buffers and results for a repeated world scan.
typedef struct Argus_Scan_State Argus_Scan_State;

/// @brief Allocates reusable scan buffers.
ARGUS_BINDINGS_API Argus_Status
argus_sim_create_scan_state(Argus_Scan_State** out) ARGUS_C_NOEXCEPT;

/// @brief Releases scan buffers.
ARGUS_BINDINGS_API void argus_sim_destroy_scan_state(Argus_Scan_State* state)
    ARGUS_C_NOEXCEPT;

/// @brief Refreshes hits for the active scene. An empty ID clears previous
/// hits.
ARGUS_BINDINGS_API Argus_Status
argus_sim_update_scan(const Argus_World* world, Argus_Scan_State* state,
                      const Argus_Scene_Manager* manager, Argus_Id active,
                      uint8_t max_bounces) ARGUS_C_NOEXCEPT;

/// @brief Returns hit count, copying at most capacity hits when out is
/// supplied.
ARGUS_BINDINGS_API size_t
argus_sim_get_scan_hits(const Argus_Scan_State* state, Argus_Hit* out,
                        size_t capacity) ARGUS_C_NOEXCEPT;

ARGUS_C_END

#endif
