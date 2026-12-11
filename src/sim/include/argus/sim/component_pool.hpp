#pragma once

#include <argus/detail/nostd_types.hpp>

#include <argus/allocator.hpp>
#include <argus/sim/entity.hpp>
#include <argus/utils/array.hpp>

#include <nostd/algorithm.hpp>
#include <nostd/array.hpp>
#include <nostd/assert.hpp>
#include <nostd/mem/allocator.hpp>
#include <nostd/meta.hpp>

namespace argus::sim {

template <nostd::Is_Trivial_Value T>
struct Component_Pool {
    nostd::Array<T> dense;
    nostd::Array<Entity_Index> dense_to_entity;
    nostd::Array<Entity_Index> sparse;
};

template <nostd::Is_Trivial_Value T>
[[nodiscard]] inline auto create_component_pool_with(
    nostd::Allocator allocator = get_default_allocator()) noexcept
    -> Component_Pool<T> {
    NOSTD_ASSERT(nostd::is_valid(allocator));
    return {.dense           = {.allocator = allocator},
            .dense_to_entity = {.allocator = allocator},
            .sparse          = {.allocator = allocator}};
}

template <nostd::Is_Trivial_Value T>
[[nodiscard]] inline bool reserve(Component_Pool<T>* pool, usize components,
                                  usize entity_slots) noexcept {
    NOSTD_ASSERT(pool != nullptr);

    const usize old_slots = pool->sparse.size;
    if (!try_reserve_growing(&pool->dense, components) ||
        !try_reserve_growing(&pool->dense_to_entity, components)) {
        return false;
    }
    if (entity_slots <= old_slots) return true;
    if (!try_resize(&pool->sparse, entity_slots)) return false;
    nostd::fill(pool->sparse.data + old_slots, INVALID_ENTITY_INDEX,
                entity_slots - old_slots);
    return true;
}

template <nostd::Is_Trivial_Value T>
inline void insert_component(Component_Pool<T>* pool, Entity_Index index,
                             T component) noexcept {
    NOSTD_ASSERT(pool != nullptr);
    NOSTD_ASSERT(index < pool->sparse.size);
    NOSTD_ASSERT(pool->sparse[index] == INVALID_ENTITY_INDEX);
    NOSTD_ASSERT(pool->dense.size < pool->dense.capacity);
    NOSTD_ASSERT(pool->dense_to_entity.size < pool->dense_to_entity.capacity);

    pool->sparse[index] = static_cast<Entity_Index>(pool->dense.size);
    nostd::append(&pool->dense, component);
    nostd::append(&pool->dense_to_entity, index);
}

template <nostd::Is_Trivial_Value T>
inline void remove_component(Component_Pool<T>* pool,
                             Entity_Index index) noexcept {
    NOSTD_ASSERT(pool != nullptr);
    NOSTD_ASSERT(has_component(*pool, index));

    const Entity_Index slot  = pool->sparse[index];
    const Entity_Index moved = *nostd::get_last(&pool->dense_to_entity);
    nostd::remove_unordered(&pool->dense, slot);
    nostd::remove_unordered(&pool->dense_to_entity, slot);
    pool->sparse[moved] = slot;
    pool->sparse[index] = INVALID_ENTITY_INDEX;
}

template <nostd::Is_Trivial_Value T>
inline void clear(Component_Pool<T>* pool) noexcept {
    NOSTD_ASSERT(pool != nullptr);

    nostd::clear(&pool->dense);
    nostd::clear(&pool->dense_to_entity);
    nostd::clear(&pool->sparse);
}

template <nostd::Is_Trivial_Value T>
inline void destroy(Component_Pool<T>* pool) noexcept {
    NOSTD_ASSERT(pool != nullptr);

    nostd::destroy(&pool->dense);
    nostd::destroy(&pool->dense_to_entity);
    nostd::destroy(&pool->sparse);
}

template <nostd::Is_Trivial_Value T>
[[nodiscard]] inline bool has_component(const Component_Pool<T>& pool,
                                        Entity_Index index) noexcept {
    return index < pool.sparse.size &&
           pool.sparse[index] != INVALID_ENTITY_INDEX;
}

template <nostd::Is_Trivial_Value T>
[[nodiscard]] inline T* get_component(Component_Pool<T>* pool,
                                      Entity_Index index) noexcept {
    NOSTD_ASSERT(pool != nullptr);
    NOSTD_ASSERT(has_component(*pool, index));
    return &pool->dense[pool->sparse[index]];
}

template <nostd::Is_Trivial_Value T>
[[nodiscard]] inline const T& get_component(const Component_Pool<T>& pool,
                                            Entity_Index index) noexcept {
    NOSTD_ASSERT(has_component(pool, index));
    return pool.dense[pool.sparse[index]];
}

}
