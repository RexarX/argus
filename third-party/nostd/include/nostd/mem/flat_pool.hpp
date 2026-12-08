#pragma once

#include <nostd/assert.hpp>
#include <nostd/defer.hpp>
#include <nostd/mem/allocator.hpp>
#include <nostd/mem/common.hpp>
#include <nostd/platform.hpp>
#include <nostd/types.hpp>

namespace nostd {

// Address space reserved up front. Growth commits pages, so pointers never move.
// The reservation is a hard cap: allocate returns null once it is full.
inline constexpr usize FLAT_POOL_DEFAULT_RESERVE = 256 * 1024 * 1024;
inline constexpr usize FLAT_POOL_COMMIT_STEP     = 64 * 1024;

struct Flat_Pool_Options {
    usize reserve          = FLAT_POOL_DEFAULT_RESERVE;
    bool decommit_on_reset = false;
#if NOSTD_DEBUG_MODE
    bool poison_on_reset = true;
#else
    bool poison_on_reset = false;
#endif
};

struct Flat_Pool_Mark {
    u8 *ptr         = nullptr;
    u8 *last        = nullptr;
    usize last_size = 0;
};

// Single-threaded bump over one virtual reservation. Individual frees do nothing.
// reset() keeps the reservation. decommit_on_reset returns physical pages.
struct Flat_Pool {
    Flat_Pool_Options options;

    u8 *base         = nullptr;
    u8 *ptr          = nullptr;
    u8 *committed    = nullptr;
    u8 *reserved_end = nullptr;
    u8 *last         = nullptr;
    usize last_size  = 0;
    usize high_water = 0;
};

NOSTD_API void init(Flat_Pool *pool, Flat_Pool_Options options = {}) noexcept;
NOSTD_API void destroy(Flat_Pool *pool) noexcept;
NOSTD_API void reset(Flat_Pool *pool) noexcept;
NOSTD_API void rewind(Flat_Pool *pool, Flat_Pool_Mark mark) noexcept;

[[nodiscard]] NOSTD_API void *allocate(
        Flat_Pool *pool,
        usize size,
        usize alignment = DEFAULT_ALIGNMENT) noexcept;

[[nodiscard]] NOSTD_API void *flat_pool_allocator_proc(
        Allocator_Mode mode,
        usize size,
        usize old_size,
        usize alignment,
        void *old_memory,
        void *data) noexcept;

[[nodiscard]] constexpr Allocator to_allocator(Flat_Pool *pool) noexcept {
    NOSTD_ASSERT(pool != nullptr);
    return {.proc = flat_pool_allocator_proc, .data = pool};
}

[[nodiscard]] constexpr Flat_Pool_Mark get_mark(const Flat_Pool &pool) noexcept {
    Flat_Pool_Mark mark{};
    mark.ptr       = pool.ptr;
    mark.last      = pool.last;
    mark.last_size = pool.last_size;
    return mark;
}

[[nodiscard]] constexpr usize get_used_bytes(const Flat_Pool &pool) noexcept {
    if (pool.base == nullptr || pool.ptr == nullptr) return 0;
    return static_cast<usize>(pool.ptr - pool.base);
}

[[nodiscard]] constexpr usize get_committed_bytes(const Flat_Pool &pool) noexcept {
    if (pool.base == nullptr || pool.committed == nullptr) return 0;
    return static_cast<usize>(pool.committed - pool.base);
}

} // namespace nostd

// Rewinds `pool` to its position at this line when the enclosing scope ends.
#define NOSTD_FLAT_POOL_SCOPE(pool) NOSTD_FLAT_POOL_SCOPE_IMPL(pool, __LINE__)
#define NOSTD_FLAT_POOL_SCOPE_IMPL(pool, id)                                                    \
    auto *const NOSTD_CONCAT(_nostd_flat_pool_, id) = (pool);                                   \
    NOSTD_ASSERT(NOSTD_CONCAT(_nostd_flat_pool_, id) != nullptr);                               \
    const auto NOSTD_CONCAT(_nostd_flat_pool_mark_, id) =                                       \
            ::nostd::get_mark(*NOSTD_CONCAT(_nostd_flat_pool_, id));                            \
    defer { ::nostd::rewind(NOSTD_CONCAT(_nostd_flat_pool_, id), NOSTD_CONCAT(_nostd_flat_pool_mark_, id)); }
