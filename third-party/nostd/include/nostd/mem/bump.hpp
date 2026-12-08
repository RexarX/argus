#pragma once

#include <nostd/mem/allocator.hpp>
#include <nostd/mem/common.hpp>
#include <nostd/platform.hpp>
#include <nostd/types.hpp>

namespace nostd {

struct Bump_Mark {
    usize offset    = 0;
    u8 *last        = nullptr;
    usize last_size = 0;
};

// Bump allocator over caller-owned storage. It never grows and never frees one block.
struct Bump {
    u8 *storage     = nullptr;
    usize capacity  = 0;
    usize offset    = 0;
    u8 *last        = nullptr;
    usize last_size = 0;
};

NOSTD_API void init(Bump *bump, void *storage, usize size) noexcept;
NOSTD_API void reset(Bump *bump) noexcept;

NOSTD_API void rewind(Bump *bump, Bump_Mark mark) noexcept;

[[nodiscard]] NOSTD_API void *allocate(
        Bump *bump,
        usize size,
        usize alignment = DEFAULT_ALIGNMENT) noexcept;

[[nodiscard]] NOSTD_API void *bump_allocator_proc(
        Allocator_Mode mode,
        usize size,
        usize old_size,
        usize alignment,
        void *old_memory,
        void *data) noexcept;

[[nodiscard]] constexpr Allocator to_allocator(Bump *bump) noexcept {
    NOSTD_ASSERT(bump != nullptr);
    return {.proc = bump_allocator_proc, .data = bump};
}

[[nodiscard]] constexpr Bump_Mark get_mark(const Bump &bump) noexcept {
    Bump_Mark mark{};
    mark.offset    = bump.offset;
    mark.last      = bump.last;
    mark.last_size = bump.last_size;
    return mark;
}

[[nodiscard]] constexpr usize get_used_bytes(const Bump &bump) noexcept { return bump.offset; }

} // namespace nostd
