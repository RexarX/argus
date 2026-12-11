#pragma once

#include <argus/detail/nostd_types.hpp>
#include <nostd/types.hpp>

namespace argus::sim {

using Slot_Index      = u32;
using Slot_Generation = u32;

inline constexpr Slot_Index INVALID_SLOT_INDEX           = nostd::U32_MAX;
inline constexpr Slot_Generation INVALID_SLOT_GENERATION = 0;

/// @brief Identity of one slot of kind `Tag`.
/// @details `Tag` is only a type name, so handles of different kinds cannot
/// be mixed. `generation` changes when the slot is freed.
/// @tparam Tag Type that names the kind of slot
template <typename Tag>
struct Handle {
    Slot_Index index           = 0;
    Slot_Generation generation = INVALID_SLOT_GENERATION;
};

template <typename Tag>
[[nodiscard]] constexpr bool operator==(Handle<Tag> a, Handle<Tag> b) noexcept {
    return a.index == b.index && a.generation == b.generation;
}

/// @brief Checks that `handle` names a slot.
/// @tparam Tag Kind of `handle`
/// @param handle Handle to test
/// @return `true` when `index` and `generation` are both valid
template <typename Tag>
[[nodiscard]] constexpr bool is_valid(Handle<Tag> handle) noexcept {
    return handle.index != INVALID_SLOT_INDEX &&
           handle.generation != INVALID_SLOT_GENERATION;
}

/// @brief Next reuse counter after `generation`.
/// @details Skips `INVALID_SLOT_GENERATION`, so a bumped counter never looks
/// like an empty handle.
/// @param generation Current counter
/// @return The following counter
[[nodiscard]] constexpr Slot_Generation get_next_generation(
    Slot_Generation generation) noexcept {
    const Slot_Generation next = generation + 1u;
    return next == INVALID_SLOT_GENERATION ? 1u : next;
}

}
