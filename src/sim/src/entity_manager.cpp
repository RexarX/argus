#include <argus/sim/entity_manager.hpp>

#include <argus/detail/nostd_types.hpp>
#include <argus/sim/entity.hpp>
#include <argus/utils/array.hpp>

#include <nostd/array.hpp>
#include <nostd/assert.hpp>
#include <nostd/atomic.hpp>
#include <nostd/math.hpp>
#include <nostd/slice.hpp>

namespace argus::sim {

namespace {

constexpr auto RELAXED = nostd::Memory_Order::RELAXED;

void publish_cursor(Entity_Manager* manager) noexcept {
    nostd::atomic_store(&manager->free_cursor,
                        static_cast<s64>(manager->free_indices.size), RELAXED);
}

}

bool reserve(Entity_Manager* manager, usize count) noexcept {
    NOSTD_ASSERT(manager != nullptr);
    return count <= INVALID_ENTITY_INDEX &&
           try_reserve_growing(&manager->free_indices, count) &&
           try_reserve_growing(&manager->generations, count);
}

bool create_entities(Entity_Manager* manager,
                     nostd::Slice<Entity> out) noexcept {
    NOSTD_ASSERT(manager != nullptr);
    NOSTD_ASSERT(!needs_flush(*manager));
    const usize recycled = nostd::min(out.size, manager->free_indices.size);
    const usize fresh    = out.size - recycled;
    if (fresh > INVALID_ENTITY_INDEX - manager->next_index) return false;
    const usize required = manager->next_index + fresh;
    if (!reserve(manager, required) ||
        !try_resize(&manager->generations, required)) {
        return false;
    }

    for (usize i = 0; i < recycled; ++i) {
        const Entity_Index index = nostd::pop(&manager->free_indices);
        const Entity_Generation generation =
            get_revived_generation(manager->generations[index]);
        manager->generations[index] = generation;
        out[i] = {.index = index, .generation = generation};
    }
    for (usize i = recycled; i < out.size; ++i) {
        const Entity_Index index    = manager->next_index++;
        manager->generations[index] = INITIAL_ALIVE_ENTITY_GENERATION;
        out[i] = {.index      = index,
                  .generation = INITIAL_ALIVE_ENTITY_GENERATION};
    }
    manager->count += out.size;
    publish_cursor(manager);
    return true;
}

Entity create_entity(Entity_Manager* manager) noexcept {
    Entity entity{};
    return create_entities(manager, {.data = &entity, .size = 1})
               ? entity
               : INVALID_ENTITY;
}

bool reserve_entities(Entity_Manager* manager,
                      nostd::Slice<Entity> out) noexcept {
    NOSTD_ASSERT(manager != nullptr);
    if (out.size > INVALID_ENTITY_INDEX) return false;

    const auto fresh_limit =
        static_cast<s64>(INVALID_ENTITY_INDEX - manager->next_index);
    const auto requested = static_cast<s64>(out.size);
    s64 before           = nostd::atomic_load(&manager->free_cursor, RELAXED);
    do {
        if (before - requested < -fresh_limit) return false;
    } while (!nostd::atomic_compare_exchange_weak(
        &manager->free_cursor, &before, before - requested, RELAXED, RELAXED));

    for (usize i = 0; i < out.size; ++i) {
        const s64 cursor = before - static_cast<s64>(i);
        if (cursor > 0) {
            const Entity_Index index =
                manager->free_indices[static_cast<usize>(cursor - 1)];
            out[i] = {.index = index,
                      .generation =
                          get_revived_generation(manager->generations[index])};
        } else {
            const auto index = static_cast<Entity_Index>(
                static_cast<s64>(manager->next_index) - cursor);
            out[i] = {.index      = index,
                      .generation = INITIAL_ALIVE_ENTITY_GENERATION};
        }
    }
    return true;
}

Entity reserve_entity(Entity_Manager* manager) noexcept {
    Entity entity{};
    return reserve_entities(manager, {.data = &entity, .size = 1})
               ? entity
               : INVALID_ENTITY;
}

bool flush(Entity_Manager* manager) noexcept {
    NOSTD_ASSERT(manager != nullptr);
    const s64 cursor      = nostd::atomic_load(&manager->free_cursor, RELAXED);
    const usize remaining = cursor > 0 ? static_cast<usize>(cursor) : 0;
    const usize fresh     = cursor < 0 ? static_cast<usize>(-cursor) : 0;
    const usize required  = manager->next_index + fresh;
    NOSTD_ASSERT(remaining <= manager->free_indices.size);
    if (!reserve(manager, required) ||
        !try_resize(&manager->generations, required)) {
        return false;
    }

    for (usize index = manager->next_index; index < required; ++index) {
        manager->generations[index] = INITIAL_ALIVE_ENTITY_GENERATION;
    }
    for (usize i = remaining; i < manager->free_indices.size; ++i) {
        const Entity_Index index = manager->free_indices[i];
        manager->generations[index] =
            get_revived_generation(manager->generations[index]);
    }
    manager->count += fresh + manager->free_indices.size - remaining;
    manager->next_index        = static_cast<Entity_Index>(required);
    manager->free_indices.size = remaining;
    publish_cursor(manager);
    return true;
}

bool destroy_entity(Entity_Manager* manager, Entity entity) noexcept {
    NOSTD_ASSERT(manager != nullptr);
    NOSTD_ASSERT(is_valid(entity));
    NOSTD_ASSERT(!needs_flush(*manager));
    if (!has_entity(*manager, entity)) return false;

    manager->generations[entity.index] =
        get_freed_generation(entity.generation);
    nostd::append(&manager->free_indices, entity.index);
    --manager->count;
    publish_cursor(manager);
    return true;
}

usize destroy_entities(Entity_Manager* manager,
                       nostd::Slice<const Entity> entities) noexcept {
    NOSTD_ASSERT(manager != nullptr);
    NOSTD_ASSERT(!needs_flush(*manager));

    usize removed = 0;
    for (const Entity entity : entities) {
        if (destroy_entity(manager, entity)) ++removed;
    }
    return removed;
}

bool clear(Entity_Manager* manager) noexcept {
    NOSTD_ASSERT(manager != nullptr);
    if (needs_flush(*manager) && !flush(manager)) return false;

    nostd::clear(&manager->free_indices);
    for (Entity_Index index = 0; index < manager->next_index; ++index) {
        Entity_Generation& generation = manager->generations[index];
        if (is_alive_generation(generation))
            generation = get_freed_generation(generation);
        nostd::append(&manager->free_indices, manager->next_index - index - 1);
    }
    manager->count = 0;
    publish_cursor(manager);
    return true;
}

void destroy(Entity_Manager* manager) noexcept {
    NOSTD_ASSERT(manager != nullptr);

    nostd::destroy(&manager->generations);
    nostd::destroy(&manager->free_indices);
    *manager = {};
}

}
