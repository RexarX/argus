#pragma once

#include <argus/detail/nostd_types.hpp>

#include <argus/platform.h>
#include <argus/error.hpp>

#include <nostd/slice.hpp>

namespace argus {

struct Workspace;
struct Bound;

/// @brief Scores one candidate. Higher is better.
/// @details The callback owns the metric. `evaluate` applies `params`, calls
/// `cast`, and reduces the hits with `score`. `workspace->user` carries
/// anything a custom callback needs.
/// @param params Candidate, one value per bound
/// @param workspace Candidate slot with sensors, hit buffers, and scene
/// @return Objective value
using Objective = f32 (*)(nostd::Slice<const f32> params,
                          Workspace* workspace) noexcept;

/// @brief Candidate generation strategy for a bounded search.
enum class Search_Method : u8 {
    DIFFERENTIAL_EVOLUTION,
    HYBRID,
    RANDOM,
    ADAPTIVE_HYBRID
};

/// @brief Evaluates one candidate using the workspace with the same index.
using Search_Job = void (*)(void* context, usize index) noexcept;

/// @brief Runs a batch of indexed jobs and waits for them to finish.
/// @details On success run every index in [0, count) exactly once, in any
/// order. On error wait for all started jobs before returning. Do not retain
/// the job context after returning.
/// @param user Dispatcher context
/// @param count Number of jobs
/// @param job Candidate evaluator
/// @param context Per-batch context passed to each job
/// @return NONE on success or a recoverable scheduling error
using Search_Dispatch = Error (*)(void* user, usize count, Search_Job job,
                                  void* context) noexcept;

/// @brief Parameters of a bounded search.
struct Search_Options {
    u64 seed             = 0;
    usize evaluations    = 256;
    usize population     = 16;
    f32 mutation         = 0.8f;
    f32 crossover        = 0.9f;
    Search_Method method = Search_Method::DIFFERENTIAL_EVOLUTION;
    /// Optional bin counts indexed by parameter. Zero denotes a scalar.
    /// Hybrid refinement polls the midpoint of alternate bins.
    nostd::Slice<const usize> bins;
    /// Optional synchronous dispatcher that overrides the native pool.
    Search_Dispatch dispatch = nullptr;
    void* dispatch_user      = nullptr;
    /// Maximum candidates per batch. Must be positive.
    usize concurrency = 4;
    /// Native worker limit. Zero selects up to four available cores.
    /// One runs batches on the caller. Callbacks must support concurrent calls
    /// when dispatch evaluates candidates concurrently.
    usize worker_count = 0;
};

/// @brief A finite objective value, or a candidate rejected by a constraint.
struct Candidate_Score {
    f32 value     = 0.0f;
    bool feasible = false;
};

/// @brief Scores a candidate, distinguishing infeasibility from errors.
using Checked_Objective = Result<Candidate_Score> (*)(
    nostd::Slice<const f32> params, Workspace* workspace) noexcept;

/// @brief Searches `bounds` for the parameter vector that raises `objective`.
/// @details The search does not read lidars, mirrors, or hits. `params`
/// enters as the initial guess and, on success, holds the best vector.
/// @param bounds Inclusive range of each dimension
/// @param objective score callback
/// @param workspaces Independent scratch for each candidate slot. At least one
/// @param params Initial guess on input, best vector on success
/// @return Best objective value or a recoverable error.
/// @warning Asserts in next cases:
/// - If `objective` is null.
/// - If `workspaces` is empty.
/// - If `params` and `bounds` differ in size.
[[nodiscard]] ARGUS_API auto optimize(nostd::Slice<const Bound> bounds,
                                      Objective objective,
                                      nostd::Slice<Workspace> workspaces,
                                      nostd::Slice<f32> params) noexcept
    -> Result<f32>;

/// @brief Searches with an explicitly configured checked objective.
/// @param bounds Inclusive finite ranges
/// @param objective Candidate evaluator
/// @param workspaces Independent mutable buffers, one per candidate slot.
/// Batch width is capped by the number of workspaces
/// @param params Feasible-range initial guess on input, winner on success
/// @param options Search controls. The budget counts rejected candidates
/// @return Best score or an error. On error, `params` is unchanged
/// @warning Asserts for a null objective, an empty workspace span, or a
/// parameter count that differs from the bounds count.
[[nodiscard]] ARGUS_API auto optimize(nostd::Slice<const Bound> bounds,
                                      Checked_Objective objective,
                                      nostd::Slice<Workspace> workspaces,
                                      nostd::Slice<f32> params,
                                      const Search_Options& options) noexcept
    -> Result<f32>;

/// @brief Searches with explicit controls and an always-feasible objective.
/// @param bounds Inclusive finite ranges
/// @param objective Candidate evaluator returning a finite score
/// @param workspaces Independent mutable buffers, one per candidate slot.
/// Batch width is capped by the number of workspaces
/// @param params Initial guess on input, winner on success
/// @param options Search controls
/// @return Best score or a recoverable error
/// @warning Asserts for a null objective, an empty workspace span, or a
/// parameter count that differs from the bounds count.
[[nodiscard]] ARGUS_API auto optimize(nostd::Slice<const Bound> bounds,
                                      Objective objective,
                                      nostd::Slice<Workspace> workspaces,
                                      nostd::Slice<f32> params,
                                      const Search_Options& options) noexcept
    -> Result<f32>;

}
