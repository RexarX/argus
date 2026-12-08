#pragma once

#include <nostd/mem/allocator.hpp>
#include <nostd/types.hpp>
#include <nostd/platform.hpp>

namespace nostd {

[[nodiscard]] NOSTD_API void *aligned_allocate(usize size, usize alignment) noexcept;

[[nodiscard]] NOSTD_API void *aligned_resize(
        void *memory,
        usize old_size,
        usize new_size,
        usize alignment) noexcept;

NOSTD_API void aligned_free(void *memory) noexcept;

inline void *aligned_allocator_proc(
        Allocator_Mode mode,
        usize size,
        usize old_size,
        usize alignment,
        void *old_memory,
        [[maybe_unused]] void *data) noexcept {
    switch (mode) {
        using enum Allocator_Mode;
        case ALLOCATE: return aligned_allocate(size, alignment);
        case RESIZE:   return aligned_resize(old_memory, old_size, size, alignment);
        case FREE:     aligned_free(old_memory); return nullptr;
        case FREE_ALL: return nullptr;
        case GET_CAPS: return detail::caps_pointer(Allocator_Caps::FREE | Allocator_Caps::MULTIPLE_THREADS);
    }
    return nullptr;
}

inline constexpr Allocator HEAP_ALLOCATOR{.proc = aligned_allocator_proc, .data = nullptr};

} // namespace nostd
