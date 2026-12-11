#ifndef ARGUS_WORKSPACE_H
#define ARGUS_WORKSPACE_H

#ifdef ARGUS_ENABLE_SIM

#include <argus/coverage.h>
#include <argus/platform.h>
#include <argus/sim/scene/scene.h>
#include <argus/target.h>
#include <argus/types.h>

#include <stddef.h>
#include <stdint.h>

ARGUS_C_BEGIN

/// @brief Scene and metrics shared by evaluation and placement.
typedef struct Argus_Problem {
    const Argus_Target* targets;
    size_t target_count;
    const Argus_Term* terms;
    size_t term_count;
    const Argus_Scene* scene;
    size_t scratch_words;
    uint8_t max_bounces;
} Argus_Problem;

/// @brief Applies the parameter vector, scans, and scores. Publishes devices
/// and hits only after successful scoring. Hit count must equal the ray count.
ARGUS_BINDINGS_API Argus_Status argus_evaluate(
    const Argus_Problem* problem, const float* params, Argus_Lidar* lidars,
    size_t lidar_count, Argus_Mirror* mirrors, size_t mirror_count,
    Argus_Hit* hits, size_t hit_count, float* score) ARGUS_C_NOEXCEPT;

ARGUS_C_END

#endif

#endif
