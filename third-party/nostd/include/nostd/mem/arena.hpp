#pragma once

#include <nostd/defer.hpp>
#include <nostd/mem/common.hpp>
#include <nostd/mem/aligned_alloc.hpp>
#include <nostd/platform.hpp>
#include <nostd/types.hpp>

namespace nostd {

inline constexpr usize ARENA_DEFAULT_CAPACITY     = 64 * 1024;
inline constexpr usize ARENA_MAX_CAPACITY         = 64 * 1024 * 1024;
inline constexpr usize ARENA_SHRINK_AFTER_RESETS  = 64;

enum class Arena_Growth : u8 {
    FIXED,     // No new blocks after the first. Allocation fails when it is full.
    GEOMETRIC, // Each new block doubles, up to max_capacity. One oversized request may exceed it.
};

struct Arena_Options {
    usize initial_capacity = ARENA_DEFAULT_CAPACITY;
    usize max_capacity     = ARENA_MAX_CAPACITY;
    Arena_Growth growth    = Arena_Growth::GEOMETRIC;
    Allocator backing      = HEAP_ALLOCATOR;
#if NOSTD_DEBUG_MODE
    bool poison_on_reset   = true;
#else
    bool poison_on_reset   = false;
#endif
};

struct alignas(DEFAULT_ALIGNMENT) Arena_Block {
    Arena_Block *next = nullptr;
    usize capacity    = 0;
};

static_assert(
        sizeof(Arena_Block) % DEFAULT_ALIGNMENT == 0,
        "Arena block payload must stay aligned to DEFAULT_ALIGNMENT!");

struct Arena_Mark {
    Arena_Block *block  = nullptr;
    u8 *ptr             = nullptr;
    usize retired_bytes = 0;
};

struct Arena_Stats {
    usize used        = 0;
    usize high_water  = 0;
    usize capacity    = 0;
    usize block_count = 0;
};

// Single-threaded bump arena over a chain of blocks from `options.backing`.
// Individual frees do nothing. reset() keeps memory: an overflowing cycle is
// replaced by one block sized to that cycle's peak.
struct Arena {
    Arena_Options options;

    Arena_Block *head      = nullptr;
    Arena_Block *spare     = nullptr;
    u8 *ptr                = nullptr;
    u8 *end                = nullptr;
    usize retired_bytes    = 0;
    usize cycle_peak       = 0;
    usize high_water       = 0;
    usize capacity_total   = 0;
    usize block_count      = 0;
    usize underused_resets = 0;
};

NOSTD_API void init(Arena *arena, Arena_Options options = {}) noexcept;
NOSTD_API void destroy(Arena *arena) noexcept;
NOSTD_API void reset(Arena *arena) noexcept;

NOSTD_API void rewind(Arena *arena, Arena_Mark mark) noexcept;

[[nodiscard]] NOSTD_API void *allocate(Arena *arena, usize size, usize alignment = DEFAULT_ALIGNMENT) noexcept;

[[nodiscard]] NOSTD_API void *arena_allocator_proc(
        Allocator_Mode mode,
        usize size,
        usize old_size,
        usize alignment,
        void *old_memory,
        void *data) noexcept;

[[nodiscard]] constexpr Allocator to_allocator(Arena *arena) noexcept {
    NOSTD_ASSERT(arena != nullptr);
    return {.proc = arena_allocator_proc, .data = arena};
}

[[nodiscard]] constexpr Arena_Mark get_mark(const Arena &arena) noexcept {
    return {
        .block = arena.head, .ptr = arena.ptr, .retired_bytes = arena.retired_bytes
    };
}

[[nodiscard]] NOSTD_API usize get_used_bytes(const Arena &arena) noexcept;
[[nodiscard]] NOSTD_API Arena_Stats get_stats(const Arena &arena) noexcept;

} // namespace nostd

// Rewinds `arena` to its position at this line when the enclosing scope ends.
#define NOSTD_ARENA_SCOPE(arena) NOSTD_ARENA_SCOPE_IMPL(arena, __LINE__)
#define NOSTD_ARENA_SCOPE_IMPL(arena, id)                                                     \
    auto *const NOSTD_CONCAT(_nostd_arena_, id) = (arena);                                    \
    NOSTD_ASSERT(NOSTD_CONCAT(_nostd_arena_, id) != nullptr);                                 \
    const auto NOSTD_CONCAT(_nostd_arena_mark_, id) =                                         \
            ::nostd::get_mark(*NOSTD_CONCAT(_nostd_arena_, id));                              \
    defer { ::nostd::rewind(NOSTD_CONCAT(_nostd_arena_, id), NOSTD_CONCAT(_nostd_arena_mark_, id)); }
