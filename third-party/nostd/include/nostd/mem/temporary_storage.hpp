#pragma once

#include <nostd/defer.hpp>
#include <nostd/mem/arena.hpp>
#include <nostd/platform.hpp>
#include <nostd/types.hpp>

namespace nostd {

// The first use creates the calling thread's arena. Backing is always the heap,
// so temporary storage cannot end up allocating from itself.
// Call destroy_temporary_storage before a long-lived thread exits, or its blocks
// stay allocated until the process exits.
NOSTD_API void init_temporary_storage(Arena_Options options = {}) noexcept;
NOSTD_API void destroy_temporary_storage() noexcept;
NOSTD_API void reset_temporary_storage() noexcept;

NOSTD_API void rewind_temporary_storage(Arena_Mark mark) noexcept;

[[nodiscard]] NOSTD_API void *allocate_temporary(usize size, usize alignment = DEFAULT_ALIGNMENT) noexcept;

[[nodiscard]] NOSTD_API bool has_temporary_storage() noexcept;

[[nodiscard]] NOSTD_API Arena *get_temporary_storage() noexcept;
[[nodiscard]] NOSTD_API Arena_Mark get_temporary_mark() noexcept;

[[nodiscard]] NOSTD_API void *temporary_allocator_proc(
        Allocator_Mode mode,
        usize size,
        usize old_size,
        usize alignment,
        void *old_memory,
        void *data) noexcept;

[[nodiscard]] constexpr Allocator get_temporary_allocator() noexcept {
    return {.proc = temporary_allocator_proc, .data = nullptr};
}

#if NOSTD_OS_WINDOWS && defined(NOSTD_BUILD_SHARED) && !defined(NOSTD_BUILDING) && defined(__clang__)
// Clang cannot use the address of a DLL-imported function as a constant expression.
inline const Allocator TEMPORARY_ALLOCATOR = get_temporary_allocator();
#else
inline constexpr Allocator TEMPORARY_ALLOCATOR = get_temporary_allocator();
#endif

} // namespace nostd

// Rewinds this thread's temporary storage to its position at this line.
#define NOSTD_TEMPORARY_SCOPE() NOSTD_TEMPORARY_SCOPE_IMPL(__COUNTER__)
#define NOSTD_TEMPORARY_SCOPE_IMPL(id)                                                   \
    const auto NOSTD_CONCAT(_nostd_temporary_mark_, id) = ::nostd::get_temporary_mark(); \
    defer { ::nostd::rewind_temporary_storage(NOSTD_CONCAT(_nostd_temporary_mark_, id)); }
