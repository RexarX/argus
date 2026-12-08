#include <nostd/mem/flat_pool.hpp>

#include <nostd/assert.hpp>
#include <nostd/mem/common.hpp>
#include <nostd/mem/virtual_memory.hpp>
#include <nostd/panic.hpp>
#include <nostd/platform.hpp>

namespace nostd {

namespace {

void scrub(const Flat_Pool &pool, u8 *begin, u8 *end) noexcept {
    if (begin == nullptr || begin >= end) [[unlikely]] {
        return;
    }

    const auto size = static_cast<usize>(end - begin);
    unpoison_memory(begin, size);
    if (pool.options.poison_on_reset) {
        fill_poison(begin, size);
    }
    poison_memory(begin, size);
}

[[nodiscard]] bool commit_through(Flat_Pool *pool, u8 *need) noexcept {
    if (need <= pool->committed)   return true;
    if (need > pool->reserved_end) return false;

    const usize page = get_page_size();
    const auto end   = static_cast<usize>(need - pool->base);
    const usize step = page > FLAT_POOL_COMMIT_STEP ? page : FLAT_POOL_COMMIT_STEP;
    usize target     = align_forward(end, step);

    const auto reserved = static_cast<usize>(pool->reserved_end - pool->base);
    if (target == USIZE_MAX || target > reserved) target = reserved;
    if (target < end) return false;

    const auto already = static_cast<usize>(pool->committed - pool->base);
    if (target <= already) {
        pool->committed = pool->base + target;
        return pool->committed >= need;
    }

    if (!commit_virtual_memory(pool->committed, target - already)) return false;
    pool->committed = pool->base + target;
    return true;
}

[[nodiscard]] void *resize_allocation(
        Flat_Pool *pool,
        void *old_memory,
        usize old_size,
        usize new_size,
        usize alignment) noexcept {
    if (old_memory == nullptr) [[unlikely]] {
        return allocate(pool, new_size, alignment);
    }
    if (new_size == 0) [[unlikely]] {
        return nullptr;
    }

    u8 *memory      = static_cast<u8 *>(old_memory);
    const bool tail = pool->last != nullptr && memory == pool->last && old_size == pool->last_size &&
                      pool->ptr == pool->last + pool->last_size;
    if (tail && is_aligned(memory, alignment)) {
        if (new_size <= old_size) {
            scrub(*pool, memory + new_size, memory + old_size);
            pool->ptr       = memory + new_size;
            pool->last_size = new_size;
            return memory;
        }

        const usize extra = new_size - old_size;
        if (memory + new_size <= pool->reserved_end && commit_through(pool, memory + new_size)) {
            unpoison_memory(memory + old_size, extra);
            pool->ptr       = memory + new_size;
            pool->last_size = new_size;
            const usize used = get_used_bytes(*pool);
            if (used > pool->high_water) pool->high_water = used;
            return memory;
        }
    }

    void *fresh = allocate(pool, new_size, alignment);
    if (fresh == nullptr) [[unlikely]] {
        return nullptr;
    }
    copy_memory(fresh, old_memory, old_size < new_size ? old_size : new_size);
    return fresh;
}

} // namespace

void init(Flat_Pool *pool, Flat_Pool_Options options) noexcept {
    NOSTD_ASSERT(pool != nullptr);
    NOSTD_ASSERT(pool->base == nullptr, "Flat pool is already initialized!");
    NOSTD_ASSERT(options.reserve != 0, "Flat pool reservation must be non-zero!");

    const usize page = get_page_size();
    usize reserve    = align_forward(options.reserve, page);
#if NOSTD_OS_WINDOWS
    const usize windows_granularity = 64 * 1024;
    if (reserve != USIZE_MAX) reserve = align_forward(reserve, windows_granularity);
#endif
    if (reserve == USIZE_MAX || reserve == 0) [[unlikely]] {
        NOSTD_PANIC("Flat pool reservation is too large!");
    }

    void *memory = reserve_virtual_memory(reserve);
    if (memory == nullptr) [[unlikely]] {
        NOSTD_PANIC("Flat pool reservation failed!");
    }

    pool->options         = options;
    pool->options.reserve = reserve;
    pool->base            = static_cast<u8 *>(memory);
    pool->ptr             = pool->base;
    pool->committed       = pool->base;
    pool->reserved_end    = pool->base + reserve;
    pool->last            = nullptr;
    pool->last_size       = 0;
    pool->high_water      = 0;
}

void destroy(Flat_Pool *pool) noexcept {
    NOSTD_ASSERT(pool != nullptr);
    if (pool->base != nullptr) {
        const usize bytes = static_cast<usize>(pool->reserved_end - pool->base);
        unpoison_memory(pool->base, get_used_bytes(*pool));
        release_virtual_memory(pool->base, bytes);
    }
    pool->base         = nullptr;
    pool->ptr          = nullptr;
    pool->committed    = nullptr;
    pool->reserved_end = nullptr;
    pool->last         = nullptr;
    pool->last_size    = 0;
}

void reset(Flat_Pool *pool) noexcept {
    NOSTD_ASSERT(pool != nullptr);
    NOSTD_ASSERT(pool->base != nullptr, "Flat pool is not initialized!");

    const usize used = get_used_bytes(*pool);
    if (used > pool->high_water) pool->high_water = used;

    if (pool->options.decommit_on_reset) {
        const usize committed = get_committed_bytes(*pool);
        if (committed != 0) {
            unpoison_memory(pool->base, used);
            decommit_virtual_memory(pool->base, committed);
            pool->committed = pool->base;
        }
    } else {
        scrub(*pool, pool->base, pool->ptr);
    }

    pool->ptr       = pool->base;
    pool->last      = nullptr;
    pool->last_size = 0;
}

void rewind(Flat_Pool *pool, Flat_Pool_Mark mark) noexcept {
    NOSTD_ASSERT(pool != nullptr);
    NOSTD_ASSERT(pool->base != nullptr, "Flat pool is not initialized!");
    NOSTD_ASSERT(mark.ptr >= pool->base && mark.ptr <= pool->ptr, "Mark does not belong to this flat pool!");
    if (mark.last != nullptr) {
        NOSTD_ASSERT(mark.last >= pool->base && mark.last + mark.last_size <= mark.ptr);
    }

    const usize used = get_used_bytes(*pool);
    if (used > pool->high_water) pool->high_water = used;
    scrub(*pool, mark.ptr, pool->ptr);
    pool->ptr       = mark.ptr;
    pool->last      = mark.last;
    pool->last_size = mark.last_size;
}

void *allocate(Flat_Pool *pool, usize size, usize alignment) noexcept {
    NOSTD_ASSERT(pool != nullptr);
    NOSTD_ASSERT(pool->base != nullptr, "Flat pool is not initialized!");
    NOSTD_ASSERT(is_power_of_two(alignment), "Alignment (%) must be a power of two!", alignment);
    if (size == 0) [[unlikely]] {
        return nullptr;
    }

    void *aligned = align_forward(static_cast<void *>(pool->ptr), alignment);
    if (aligned == nullptr) [[unlikely]] {
        return nullptr;
    }

    u8 *result = static_cast<u8 *>(aligned);
    if (result < pool->base || result > pool->reserved_end) [[unlikely]] {
        return nullptr;
    }
    if (size > static_cast<usize>(pool->reserved_end - result)) [[unlikely]] {
        return nullptr;
    }
    if (!commit_through(pool, result + size)) [[unlikely]] {
        return nullptr;
    }

    pool->ptr       = result + size;
    pool->last      = result;
    pool->last_size = size;
    const usize used = get_used_bytes(*pool);
    if (used > pool->high_water) pool->high_water = used;
    unpoison_memory(result, size);
    return result;
}

void *flat_pool_allocator_proc(
        Allocator_Mode mode,
        usize size,
        usize old_size,
        usize alignment,
        void *old_memory,
        void *data) noexcept {
    if (mode == Allocator_Mode::GET_CAPS) {
        return detail::caps_pointer(Allocator_Caps::FREE_ALL | Allocator_Caps::RESIZE_IN_PLACE);
    }

    auto *pool = static_cast<Flat_Pool *>(data);
    NOSTD_ASSERT(pool != nullptr);
    switch (mode) {
        using enum Allocator_Mode;
        case ALLOCATE: return allocate(pool, size, alignment);
        case RESIZE:   return resize_allocation(pool, old_memory, old_size, size, alignment);
        case FREE:     return nullptr;
        case FREE_ALL: reset(pool); return nullptr;
        case GET_CAPS: return detail::caps_pointer(Allocator_Caps::FREE_ALL | Allocator_Caps::RESIZE_IN_PLACE);
    }
    return nullptr;
}

} // namespace nostd
