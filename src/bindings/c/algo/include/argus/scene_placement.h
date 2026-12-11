#ifndef ARGUS_SCENE_PLACEMENT_H
#define ARGUS_SCENE_PLACEMENT_H

#ifdef ARGUS_ENABLE_SCENE_PLACEMENT

#include <argus/scene_config.h>
#include <argus/coverage.h>
#include <argus/optimize.h>
#include <argus/placement.h>
#include <argus/platform.h>
#include <argus/sim/instance.h>
#include <argus/types.h>

#include <stddef.h>
#include <stdint.h>

ARGUS_C_BEGIN

/// @brief Scene geometry, solver state and latest verified solution.
typedef struct Argus_Prepared_Scene Argus_Prepared_Scene;

/// @brief Optional scoring and feasibility controls for prepared placement.
/// Term records and callback user data must outlive the prepared scene.
typedef struct Argus_Scene_Prepare_Options {
    const Argus_Term* terms;
    size_t term_count, scratch_words;
    uint8_t max_bounces;
    Argus_Placement_Constraint constraint;
    void* constraint_user;
    Argus_Search_Dispatch dispatch;
    void* dispatch_user;
} Argus_Scene_Prepare_Options;

/// @brief Returns prepared scene defaults with one reflection per ray.
ARGUS_BINDINGS_API Argus_Scene_Prepare_Options
argus_scene_prepare_options(void) ARGUS_C_NOEXCEPT;

/// @brief Prepares geometry and placement inputs. The instance must outlive the
/// prepared scene.
ARGUS_BINDINGS_API Argus_Status argus_prepare_scene(
    const Argus_Scene_Config* config, const Argus_Instance* instance,
    const Argus_Scene_Prepare_Options* options,
    Argus_Prepared_Scene** out) ARGUS_C_NOEXCEPT;

/// @brief Releases prepared geometry and solver storage.
ARGUS_BINDINGS_API void argus_destroy_prepared_scene(
    Argus_Prepared_Scene* scene) ARGUS_C_NOEXCEPT;

/// @brief Solves prepared placement and records a verified winner.
ARGUS_BINDINGS_API Argus_Status
argus_optimize_scene(Argus_Prepared_Scene* scene, float* score,
                          Argus_Placement_Report* report) ARGUS_C_NOEXCEPT;

/// @brief Applies the latest verified winner to the editable configuration.
ARGUS_BINDINGS_API Argus_Status argus_apply_scene_winner(
    Argus_Scene_Config* config,
    const Argus_Prepared_Scene* scene) ARGUS_C_NOEXCEPT;

/// @brief Returns counts when output pointers are null, otherwise copies
/// geometry when both arrays are large enough. Counts are read and written in
/// place.
ARGUS_BINDINGS_API Argus_Status argus_get_scene_geometry(
    const Argus_Prepared_Scene* scene, Argus_Float3* vertices,
    size_t* vertex_count, Argus_Uint3* triangles,
    size_t* triangle_count) ARGUS_C_NOEXCEPT;

/// @brief Returns counts when device outputs are null. Otherwise copies the
/// winner and patterns into caller storage. Frames are optional.
ARGUS_BINDINGS_API Argus_Status argus_get_scene_winner(
    const Argus_Prepared_Scene* scene, Argus_Lidar* lidars, size_t* lidar_count,
    Argus_Mirror* mirrors, size_t* mirror_count, Argus_Float3* directions,
    size_t* direction_count, Argus_Rotation* lidar_rotations,
    Argus_Rotation* mirror_rotations) ARGUS_C_NOEXCEPT;

ARGUS_C_END

#endif

#endif
