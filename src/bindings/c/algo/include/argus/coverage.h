#ifndef ARGUS_COVERAGE_H
#define ARGUS_COVERAGE_H

#include <argus/platform.h>
#include <argus/types.h>

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

ARGUS_C_BEGIN

/// @brief Uniform voxel grid. Voxel size in meters.
typedef struct Argus_Grid {
    Argus_Float3 min;
    float voxel;
    Argus_Uint3 dims;
} Argus_Grid;

/// @brief Owned voxel IDs and square-meter areas.
typedef struct Argus_Surface Argus_Surface;

/// @brief Returns the voxel containing the point, biased against its normal.
ARGUS_BINDINGS_API Argus_Status argus_try_get_voxel_id(
    Argus_Grid grid, Argus_Float3 point, Argus_Float3 normal, uint32_t* id,
    bool* exists) ARGUS_C_NOEXCEPT;

/// @brief Samples mesh surface voxels inside the grid.
ARGUS_BINDINGS_API Argus_Status
argus_surface_voxels(Argus_Mesh_View mesh, Argus_Grid grid,
                          Argus_Surface** out) ARGUS_C_NOEXCEPT;

/// @brief Frees a surface and invalidates its arrays.
ARGUS_BINDINGS_API void argus_destroy_surface(Argus_Surface* surface)
    ARGUS_C_NOEXCEPT;

/// @brief Borrows the surface arrays until the surface is destroyed.
ARGUS_BINDINGS_API size_t
argus_get_surface(const Argus_Surface* surface, const uint32_t** voxels,
                       const float** area) ARGUS_C_NOEXCEPT;

/// @brief Inputs to one metric evaluation. Hits are ordered by lidar and ray.
typedef struct Argus_Eval {
    const Argus_Lidar* lidars;
    size_t lidar_count;
    const Argus_Hit* hits;
    size_t hit_count;
    const Argus_Surface* surface;
    uint64_t* scratch;
    size_t scratch_words;
} Argus_Eval;

/// @brief Accepts or rejects a hit for coverage.
typedef Argus_Status (*Argus_Hit_Filter)(void* user, const Argus_Hit* hit,
                                         bool* accept);

/// @brief Writes target/group masks and one fraction per group.
/// Pointers and the evaluation expire when the callback returns.
typedef Argus_Status (*Argus_Combine)(void* user, const Argus_Eval* eval,
                                      uint64_t* masks, size_t mask_count,
                                      float* group_coverage,
                                      size_t group_count);

/// @brief Coverage geometry, grouping, and optional callbacks.
/// Voxel IDs must be sorted and unique. Groups has one entry per lidar.
/// Areas has one entry per target when evaluating blind area.
typedef struct Argus_Coverage {
    Argus_Grid grid;
    const uint32_t* targets;
    size_t target_count;
    const float* area;
    size_t area_count;
    const uint8_t* groups;
    size_t group_count;
    const float* group_weights;
    size_t weight_count;
    Argus_Hit_Filter accept;
    void* accept_user;
    Argus_Combine combine;
    void* combine_user;
} Argus_Coverage;

/// @brief Built-in or custom scoring function.
typedef uint8_t Argus_Metric;
enum {
    ARGUS_COVERAGE,
    ARGUS_BLIND_AREA,
    ARGUS_HIT_DENSITY_CV,
    ARGUS_CUSTOM_METRIC
};

/// @brief Supplies a scalar metric value. The evaluation expires on return.
typedef Argus_Status (*Argus_Metric_Callback)(void* user,
                                              const Argus_Eval* eval,
                                              float* out);

/// @brief Weighted metric. Built-ins require coverage. A custom metric requires
/// callback.
typedef struct Argus_Term {
    Argus_Metric metric;
    const Argus_Coverage* coverage;
    Argus_Metric_Callback callback;
    void* user;
    float weight;
} Argus_Term;

/// @brief Calculates the mask words needed for the given target and group
/// counts.
ARGUS_BINDINGS_API Argus_Status argus_scratch_words(
    size_t targets, size_t groups, size_t* out) ARGUS_C_NOEXCEPT;

/// @brief Computes the union of hits in each group, writing masks and
/// fractions.
ARGUS_BINDINGS_API Argus_Status
argus_combine_union(const Argus_Eval* eval, const Argus_Coverage* coverage,
                         uint64_t* masks, size_t mask_count, float* fractions,
                         size_t fraction_count) ARGUS_C_NOEXCEPT;

/// @brief Computes a weighted sum of metrics.
ARGUS_BINDINGS_API Argus_Status argus_score(const Argus_Term* terms,
                                                 size_t term_count,
                                                 const Argus_Eval* eval,
                                                 float* out) ARGUS_C_NOEXCEPT;

ARGUS_C_END

#endif
