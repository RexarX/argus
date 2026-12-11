#ifndef ARGUS_SIM_BACKEND_H
#define ARGUS_SIM_BACKEND_H

#include <argus/platform.h>
#include <argus/types.h>

#include <stddef.h>
#include <stdint.h>

ARGUS_C_BEGIN

/// @brief Which implementation handles ray intersections.
typedef uint8_t Argus_Backend;
enum { ARGUS_BACKEND_EMBREE, ARGUS_BACKEND_USER_CALLBACK };

/// @brief Returns the number of compiled backends, writing at most capacity
/// entries.
ARGUS_BINDINGS_API size_t argus_sim_compiled_backends(
    Argus_Backend* out, size_t capacity) ARGUS_C_NOEXCEPT;

/// @brief Returns the number of usable backends, writing at most capacity
/// entries.
ARGUS_BINDINGS_API size_t argus_sim_available_backends(
    Argus_Backend* out, size_t capacity) ARGUS_C_NOEXCEPT;

/// @brief Writes the preferred available backend.
ARGUS_BINDINGS_API Argus_Status argus_sim_preferred_backend(Argus_Backend* out)
    ARGUS_C_NOEXCEPT;

ARGUS_C_END

#endif
