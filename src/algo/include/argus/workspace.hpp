#pragma once

#include <argus/detail/nostd_types.hpp>

#include <argus/coverage.hpp>
#include <argus/lidar.hpp>
#include <argus/mirror.hpp>
#include <argus/target.hpp>
#include <argus/types.hpp>

#ifdef ARGUS_ENABLE_SIM
#include <argus/sim/scene/scene.hpp>
#endif

#include <nostd/slice.hpp>

namespace argus {

/// @brief Shared, read-only inputs of one optimization problem.
/// @details Every thread reads the same `Problem`. Pattern spans stored in
/// the lidars may be shared. `scene` is the world when the simulation
/// module is built. Fields with no `targets` entry stay at the value on the
/// lidar or mirror. `terms` is the in-memory score configuration.
struct Problem {
    nostd::Slice<const Target> targets;
    nostd::Slice<const Term> terms;
#ifdef ARGUS_ENABLE_SIM
    sim::Scene scene;
#endif
    u8 max_bounces = 0;
};

/// @brief Scratch for one candidate slot in an objective batch.
/// @details The caller owns every span. Parallel evaluation uses one
/// `Workspace` per candidate slot, each with its own lidar, mirror, hit, and
/// scratch storage. A slot may be used on different threads across batches.
/// Pattern spans inside the lidars may alias a shared read-only buffer.
/// `user` is untouched by the optimizer. `scratch` must be `scratch_words`
/// long for `combine_union`.
struct Workspace {
    const Problem* problem = nullptr;
    nostd::Slice<Lidar> lidars;
    nostd::Slice<Mirror> mirrors;
    nostd::Slice<Hit> hits;
    nostd::Slice<u64> scratch;
    void* user = nullptr;
};

}
