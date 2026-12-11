#ifndef ARGUS_SIM_SCENE_SCENE_H
#define ARGUS_SIM_SCENE_SCENE_H

#include <argus/platform.h>
#include <argus/sim/backend.h>
#include <argus/sim/instance.h>
#include <argus/types.h>

#include <stddef.h>

ARGUS_C_BEGIN

/// @brief Standalone scene or reference to a scene manager's current
/// acceleration structure.
typedef struct Argus_Scene Argus_Scene;

/// @brief Writes one hit per ray. Array pointers are valid only for this call.
/// The caller keeps user data alive until the callback scene is destroyed.
typedef Argus_Status (*Argus_Trace_Callback)(void* user, const Argus_Ray* rays,
                                             Argus_Hit* hits, size_t count);

/// @brief Builds a tracing scene and copies its geometry for the call.
ARGUS_BINDINGS_API Argus_Status
argus_sim_create_scene(const Argus_Instance* instance, Argus_Mesh_View mesh,
                       Argus_Scene** out) ARGUS_C_NOEXCEPT;

/// @brief Creates a scene using a caller-supplied intersection function.
ARGUS_BINDINGS_API Argus_Status argus_sim_create_callback_scene(
    const Argus_Instance* instance, Argus_Trace_Callback trace, void* user,
    Argus_Scene** out) ARGUS_C_NOEXCEPT;

/// @brief Releases an owned scene or manager scene reference.
ARGUS_BINDINGS_API void argus_sim_destroy_scene(Argus_Scene* scene)
    ARGUS_C_NOEXCEPT;

/// @brief Queries the backend of a tracing scene.
ARGUS_BINDINGS_API Argus_Status argus_sim_scene_backend(
    const Argus_Scene* scene, Argus_Backend* out) ARGUS_C_NOEXCEPT;

/// @brief Traces count rays and writes count hits in input order.
ARGUS_BINDINGS_API Argus_Status
argus_sim_trace(const Argus_Scene* scene, const Argus_Ray* rays, size_t count,
                Argus_Hit* hits) ARGUS_C_NOEXCEPT;

ARGUS_C_END

#endif
