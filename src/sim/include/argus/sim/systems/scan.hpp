#pragma once

#include <argus/detail/nostd_types.hpp>

#include <argus/platform.h>
#include <argus/allocator.hpp>
#include <argus/error.hpp>
#include <argus/lidar.hpp>
#include <argus/mirror.hpp>
#include <argus/sim/scene/manager.hpp>
#include <argus/types.hpp>

#include <nostd/array.hpp>
#include <nostd/assert.hpp>
#include <nostd/mem/allocator.hpp>

namespace argus::sim {

struct World;

/// @brief Hits and scratch buffers for repeated `update_scan` calls.
struct Scan_State {
    nostd::Array<Hit> hits;
    u8 max_bounces = 0;
    /// Scratch inputs. Borrowed pattern views are refreshed on each scan.
    nostd::Array<Lidar> lidars;
    nostd::Array<Mirror> mirrors;
};

/// @brief Creates scan state whose hit buffer uses `allocator`.
/// @param allocator Allocator for scan buffers
/// @return Empty scan state with zero bounces
/// @warning Asserts if `allocator` is invalid.
[[nodiscard]] inline Scan_State create_scan_state_with(
    nostd::Allocator allocator = get_default_allocator()) noexcept {
    NOSTD_ASSERT(nostd::is_valid(allocator));
    return {
        .hits    = {.allocator = allocator},
        .lidars  = {.allocator = allocator},
        .mirrors = {.allocator = allocator},
    };
}

/// @brief Releases the buffers owned by this record.
/// @param value Record to destroy
/// @warning Asserts if `value` is null.
inline void destroy(Scan_State* value) noexcept {
    NOSTD_ASSERT(value != nullptr);
    nostd::destroy(&value->hits);
    nostd::destroy(&value->lidars);
    nostd::destroy(&value->mirrors);
}

/// @brief Casts every lidar in `world` against the active acceleration
/// structure.
/// @details Clears `state.hits` when there is no lidar or no acceleration
/// structure, or if the scan fails. Otherwise `hits` is one hit per pattern
/// sample.
/// @param world World to read
/// @param state Output hits and the bounce limit
/// @param scenes Scene manager to read
/// @param active Scene to cast against
/// @return Nothing, or a recoverable `Error` from `cast`
/// @warning Asserts in next cases:
/// - If `state` is null.
/// - If `cast` asserts.
[[nodiscard]] ARGUS_API auto update_scan(const World& world, Scan_State* state,
                                         const Scene_Manager& scenes,
                                         Scene_Handle active) noexcept
    -> Result<void>;

}
