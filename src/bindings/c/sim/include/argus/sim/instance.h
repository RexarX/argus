#ifndef ARGUS_SIM_INSTANCE_H
#define ARGUS_SIM_INSTANCE_H

#include <argus/platform.h>
#include <argus/sim/backend.h>
#include <argus/types.h>

ARGUS_C_BEGIN

/// @brief Owning handle for a tracing backend. Keep it alive while scenes use
/// it.
typedef struct Argus_Instance Argus_Instance;

/// @brief Opens the preferred backend.
ARGUS_BINDINGS_API Argus_Status argus_sim_create_instance(Argus_Instance** out)
    ARGUS_C_NOEXCEPT;

/// @brief Opens the requested backend.
ARGUS_BINDINGS_API Argus_Status argus_sim_create_instance_for(
    Argus_Backend backend, Argus_Instance** out) ARGUS_C_NOEXCEPT;

/// @brief Releases the instance after its scenes have been destroyed.
ARGUS_BINDINGS_API void argus_sim_destroy_instance(Argus_Instance* instance)
    ARGUS_C_NOEXCEPT;

/// @brief Queries the backend of a live instance.
ARGUS_BINDINGS_API Argus_Status argus_sim_instance_backend(
    const Argus_Instance* instance, Argus_Backend* out) ARGUS_C_NOEXCEPT;

ARGUS_C_END

#endif
