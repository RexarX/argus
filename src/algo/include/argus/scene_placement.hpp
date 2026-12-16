#pragma once

#ifdef ARGUS_ENABLE_SCENE_PLACEMENT
#include <argus/detail/nostd_types.hpp>

#include <argus/platform.h>
#include <argus/error.hpp>
#include <argus/placement.hpp>
#include <argus/scene_config.hpp>
#include <argus/sim/instance.hpp>
#include <argus/types.hpp>

#include <nostd/slice.hpp>

namespace argus {

/// @brief Owned geometry, solver inputs and latest verified solution.
struct Prepared_Scene;

/// @brief Runtime settings supplied by the C++ caller.
/// @details Terms and callback contexts are borrowed for the prepared scene's
/// lifetime. Scorers, constraints, and backends must support concurrent calls
/// when placement evaluates with multiple workers.
struct Scene_Prepare_Options {
    nostd::Slice<const Term> terms;
    usize scratch_words             = 0;
    u8 max_bounces                  = 1;
    Placement_Constraint constraint = nullptr;
    void* constraint_user           = nullptr;
    Search_Dispatch dispatch        = nullptr;
    void* dispatch_user             = nullptr;
};

/// @brief Imports geometry and builds a scene on an existing instance.
/// @details The editable config may be destroyed after this call. The
/// instance must outlive the prepared scene. No threads are started.
/// @param config Editable scene
/// @param instance Live simulation instance with mesh scene support
/// @param options Borrowed scoring and feasibility inputs and dispatcher
/// @return Owned prepared scene or recoverable error
[[nodiscard]] ARGUS_API auto prepare_scene(
    const Scene_Config& config, sim::Instance instance,
    const Scene_Prepare_Options& options = {}) noexcept
    -> Result<Prepared_Scene*>;

/// @brief Runs placement from the authored layout and stores a feasible winner.
/// @param scene Prepared scene
/// @param report Optional evaluation counts and feasibility diagnostics
/// @return Verified score or recoverable error
[[nodiscard]] ARGUS_API auto optimize_scene(
    Prepared_Scene* scene, Placement_Report* report = nullptr) noexcept
    -> Result<f32>;

/// @brief Applies the verified winner to editable devices by ID and kind.
/// @details The scene may reorder devices. All changes take effect together.
/// Optics, positions and angles are written only for fields selected by the
/// search. Mounted positions derive from anchors and authored angles.
/// @param config Destination scene
/// @param scene Prepared scene with a successful solve
/// @return Success or a recoverable error without partial edits
[[nodiscard]] ARGUS_API auto apply_scene_winner(
    Scene_Config* config, const Prepared_Scene& scene) noexcept -> Result<void>;

/// @brief Releases the prepared scene and all its buffers.
/// @param scene Owned prepared scene. Null is a no-op
ARGUS_API void destroy(Prepared_Scene* scene) noexcept;

/// @brief Returns geometry in the same primitive order used for mounts.
/// @param scene Prepared scene
/// @return Mesh view borrowed until scene destruction
[[nodiscard]] ARGUS_API Mesh_View
get_scene_geometry(const Prepared_Scene& scene) noexcept;

/// @brief Returns resolved winner poses, or empty spans before a solve
/// succeeds.
/// @param scene Prepared scene
/// @return Views borrowed until the next solve or destruction
[[nodiscard]] ARGUS_API Placement_Poses
get_scene_winner(const Prepared_Scene& scene) noexcept;

}
#endif
