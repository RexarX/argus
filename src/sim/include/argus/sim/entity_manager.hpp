#pragma once

#include <argus/detail/nostd_types.hpp>

#include <argus/platform.h>
#include <argus/allocator.hpp>
#include <argus/sim/entity.hpp>

#include <nostd/array.hpp>
#include <nostd/assert.hpp>
#include <nostd/atomic.hpp>
#include <nostd/mem/allocator.hpp>
#include <nostd/slice.hpp>

namespace argus::sim {

struct Entity_Manager {
    /// Encoded generation per slot (alive bit + reuse counter).
    nostd::Array<Entity_Generation> generations;
    /// Recycled slot indices. Entries at `[free_cursor, size)` are reserved
    /// but not yet flushed
    nostd::Array<Entity_Index> free_indices;

    /// Number of living entities
    usize count = 0;
    /// Cursor for free list (negative means reserved brand-new indices)
    alignas(8) mutable s64 free_cursor = 0;
    /// Next never-used index (thread-safe)
    Entity_Index next_index = 0;
};

[[nodiscard]] inline Entity_Manager create_entity_manager_with(
    nostd::Allocator allocator = get_default_allocator()) noexcept {
    NOSTD_ASSERT(nostd::is_valid(allocator));
    return {
        .generations  = {.allocator = allocator},
        .free_indices = {.allocator = allocator},
    };
}

ARGUS_API bool clear(Entity_Manager* entity_manager) noexcept;
ARGUS_API void destroy(Entity_Manager* entity_manager) noexcept;
ARGUS_API bool reserve(Entity_Manager* entity_manager, usize count) noexcept;

ARGUS_API bool flush(Entity_Manager* entity_manager) noexcept;
[[nodiscard]] inline bool needs_flush(
    const Entity_Manager& entity_manager) noexcept {
    return nostd::atomic_load(&entity_manager.free_cursor,
                              nostd::Memory_Order::RELAXED) !=
           static_cast<s64>(entity_manager.free_indices.size);
}

[[nodiscard]] ARGUS_API Entity
create_entity(Entity_Manager* entity_manager) noexcept;
ARGUS_API bool create_entities(Entity_Manager* entity_manager,
                               nostd::Slice<Entity> out) noexcept;
[[nodiscard]] ARGUS_API Entity
reserve_entity(Entity_Manager* entity_manager) noexcept;
ARGUS_API bool reserve_entities(Entity_Manager* entity_manager,
                                nostd::Slice<Entity> out) noexcept;
ARGUS_API bool destroy_entity(Entity_Manager* entity_manager,
                              Entity entity) noexcept;
ARGUS_API usize destroy_entities(Entity_Manager* entity_manager,
                                 nostd::Slice<const Entity> entities) noexcept;
[[nodiscard]] inline bool has_entity(const Entity_Manager& entity_manager,
                                     Entity entity) noexcept {
    NOSTD_ASSERT(is_valid(entity));
    if (!is_valid(entity) || entity.index >= entity_manager.generations.size)
        [[unlikely]] {
        return false;
    }
    const Entity_Generation stored = entity_manager.generations[entity.index];
    return stored == entity.generation && is_alive_generation(stored);
}

[[nodiscard]] inline Entity_Generation get_entity_generation(
    const Entity_Manager& entity_manager, Entity_Index index) noexcept {
    NOSTD_ASSERT(index < entity_manager.generations.size);
    return entity_manager.generations[index];
}

[[nodiscard]] inline Entity_Generation try_get_entity_generation(
    const Entity_Manager& entity_manager, Entity_Index index) noexcept {
    if (index >= entity_manager.generations.size) {
        return INVALID_ENTITY_GENERATION;
    }
    return entity_manager.generations[index];
}

}
