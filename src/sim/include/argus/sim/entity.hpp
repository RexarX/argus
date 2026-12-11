#pragma once

#include <argus/sim/handle.hpp>

namespace argus::sim {

using Entity_Index      = Slot_Index;
using Entity_Generation = Slot_Generation;

inline constexpr Entity_Index INVALID_ENTITY_INDEX = INVALID_SLOT_INDEX;
inline constexpr Entity_Generation INVALID_ENTITY_GENERATION =
    INVALID_SLOT_GENERATION;

inline constexpr Entity_Generation ENTITY_GENERATION_ALIVE_BIT    = 0x80000000u;
inline constexpr Entity_Generation ENTITY_GENERATION_COUNTER_MASK = 0x7fffffffu;
inline constexpr Entity_Generation INITIAL_ALIVE_ENTITY_GENERATION =
    ENTITY_GENERATION_ALIVE_BIT;

[[nodiscard]] constexpr bool is_alive_generation(
    Entity_Generation generation) noexcept {
    return generation != INVALID_ENTITY_GENERATION &&
           (generation & ENTITY_GENERATION_ALIVE_BIT) != 0;
}

[[nodiscard]] constexpr Entity_Generation get_freed_generation(
    Entity_Generation alive_generation) noexcept {
    Entity_Generation counter =
        ((alive_generation & ENTITY_GENERATION_COUNTER_MASK) + 1) &
        ENTITY_GENERATION_COUNTER_MASK;
    if (counter == ENTITY_GENERATION_COUNTER_MASK) [[unlikely]] {
        counter = 0;
    }
    return counter;
}

[[nodiscard]] constexpr Entity_Generation get_revived_generation(
    Entity_Generation freed_generation) noexcept {
    return (freed_generation & ENTITY_GENERATION_COUNTER_MASK) |
           ENTITY_GENERATION_ALIVE_BIT;
}

struct Entity {
    Entity_Index index = 0;
    /// Needed to avoid dangling references when reusing entity slots
    Entity_Generation generation = INVALID_ENTITY_GENERATION;
};

[[nodiscard]] constexpr bool operator==(Entity a, Entity b) noexcept {
    return a.index == b.index && a.generation == b.generation;
}

inline constexpr Entity INVALID_ENTITY = {
    .index = INVALID_ENTITY_INDEX, .generation = INVALID_ENTITY_GENERATION};

[[nodiscard]] constexpr bool is_valid(Entity entity) noexcept {
    return entity.index != INVALID_ENTITY_INDEX &&
           is_alive_generation(entity.generation);
}

}
