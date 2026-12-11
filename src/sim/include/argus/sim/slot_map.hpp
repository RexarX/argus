#pragma once

#include <argus/detail/nostd_types.hpp>

#include <argus/sim/handle.hpp>
#include <argus/utils/array.hpp>

#include <nostd/array.hpp>
#include <nostd/assert.hpp>
#include <nostd/meta.hpp>

namespace argus::sim {

/// @brief Indexed slot with an explicit occupancy flag and generation.
template <nostd::Is_Trivial_Value T>
struct Slot {
    T value                    = {};
    Slot_Generation generation = 0;
    Slot_Index next_free       = 0;
    bool occupied              = false;
};

/// @brief Slot storage with generation checks and a free list.
template <typename Tag, nostd::Is_Trivial_Value T>
struct Slot_Map {
    nostd::Array<Slot<T>> slots;
    Slot_Index free_head = 0;
};

/// @brief Stores a value and returns its handle, or an invalid handle on
/// allocation failure.
/// @warning Asserts if the map pointer is null.
template <typename Tag, nostd::Is_Trivial_Value T>
[[nodiscard]] inline auto insert(Slot_Map<Tag, T>* map, T value) noexcept
    -> Handle<Tag> {
    NOSTD_ASSERT(map != nullptr);

    Slot_Index index = 0;
    if (map->free_head == 0) {
        if (map->slots.size >= INVALID_SLOT_INDEX ||
            !try_append(&map->slots, Slot<T>{})) {
            return {};
        }
        index = static_cast<Slot_Index>(map->slots.size - 1);
    } else {
        index          = map->free_head - 1;
        map->free_head = map->slots[index].next_free;
    }

    Slot<T>& slot = map->slots[index];
    if (slot.generation == 0) slot.generation = 1;
    slot.value    = value;
    slot.occupied = true;
    return {.index = index, .generation = slot.generation};
}

/// @brief A transferred value and whether the slot existed.
template <nostd::Is_Trivial_Value T>
struct Try_Remove {
    T value{};
    bool exists = false;
};

/// @brief Removes a slot and transfers its value to the caller.
/// @warning Asserts if the map is null.
template <typename Tag, nostd::Is_Trivial_Value T>
[[nodiscard]] inline Try_Remove<T> try_remove(Slot_Map<Tag, T>* map, Handle<Tag> handle) noexcept {
    NOSTD_ASSERT(map != nullptr);
    if (!has(*map, handle)) return {};

    Slot<T>& slot   = map->slots[handle.index];
    const T value = slot.value;
    slot.value      = {};
    slot.occupied   = false;
    slot.generation = get_next_generation(slot.generation);
    slot.next_free  = map->free_head;
    map->free_head  = handle.index + 1;

    return {.value = value, .exists = true};
}

/// @brief Checks whether the handle names a live slot.
template <typename Tag, nostd::Is_Trivial_Value T>
[[nodiscard]] inline bool has(const Slot_Map<Tag, T>& map,
                              Handle<Tag> handle) noexcept {
    if (!is_valid(handle) || handle.index >= map.slots.size) return false;
    const Slot<T>& slot = map.slots[handle.index];
    return slot.occupied && slot.generation == handle.generation;
}

/// @brief Gets a mutable payload or null for a stale handle.
/// @warning Asserts if the map pointer is null.
template <typename Tag, nostd::Is_Trivial_Value T>
[[nodiscard]] inline T* get(Slot_Map<Tag, T>* map,
                            Handle<Tag> handle) noexcept {
    NOSTD_ASSERT(map != nullptr);
    return has(*map, handle) ? &map->slots[handle.index].value : nullptr;
}

/// @brief Gets a payload or null for a stale handle.
template <typename Tag, nostd::Is_Trivial_Value T>
[[nodiscard]] inline const T* get(const Slot_Map<Tag, T>& map,
                                  Handle<Tag> handle) noexcept {
    return has(map, handle) ? &map.slots[handle.index].value : nullptr;
}

}
