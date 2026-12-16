#ifndef ARGUS_OPTIMIZE_H
#define ARGUS_OPTIMIZE_H

#include <argus/bound.h>
#include <argus/platform.h>
#include <argus/types.h>

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

ARGUS_C_BEGIN

/// @brief Search strategy.
typedef uint8_t Argus_Search_Method;
enum {
    ARGUS_DIFFERENTIAL_EVOLUTION,
    ARGUS_HYBRID,
    ARGUS_RANDOM,
    ARGUS_ADAPTIVE_HYBRID
};

/// @brief Runs the candidate with the given index.
typedef void (*Argus_Search_Job)(void* context, size_t index);

/// @brief Runs each index once and waits for all started jobs, even on failure.
/// The job and context expire when the dispatcher returns.
typedef Argus_Status (*Argus_Search_Dispatch)(void* user, size_t count,
                                              Argus_Search_Job job,
                                              void* context);

/// @brief Controls for bounded search. Zero bin count denotes a scalar.
typedef struct Argus_Search_Options {
    uint64_t seed;
    size_t evaluations, population;
    float mutation, crossover;
    Argus_Search_Method method;
    const size_t* bins;
    size_t bin_count;
    Argus_Search_Dispatch dispatch;
    void* dispatch_user;
    /// Maximum candidates per batch. Must be positive.
    size_t concurrency;
    /// Native worker limit. Zero selects up to four available cores.
    /// A custom dispatcher takes precedence.
    size_t worker_count;
} Argus_Search_Options;

/// @brief Objective score and feasibility of a candidate.
typedef struct Argus_Candidate_Score {
    float value;
    bool feasible;
} Argus_Candidate_Score;

/// @brief Evaluates one candidate, or reports an error. Arguments expire on
/// return.
/// @details The callback and shared state must support concurrent calls when
/// the search uses multiple workers.
typedef Argus_Status (*Argus_Objective)(void* user, const float* params,
                                        size_t count,
                                        Argus_Candidate_Score* out);

/// @brief Returns defaults for bounded search.
ARGUS_BINDINGS_API Argus_Search_Options argus_search_options(void)
    ARGUS_C_NOEXCEPT;

/// @brief Searches from params and replaces it with the winner on success.
ARGUS_BINDINGS_API Argus_Status argus_optimize(
    const Argus_Bound* bounds, size_t count, Argus_Objective objective,
    void* user, float* params, const Argus_Search_Options* options,
    float* score) ARGUS_C_NOEXCEPT;

ARGUS_C_END

#endif
