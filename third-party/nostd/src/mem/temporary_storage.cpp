#include <nostd/mem/temporary_storage.hpp>

#include <nostd/assert.hpp>
#include <nostd/types.hpp>

namespace nostd {

namespace {

// The arena belongs to the calling thread, so these are not shared atomics.
thread_local Arena g_arena{};
thread_local bool g_ready = false;

[[nodiscard]] Arena *ensure_temporary_storage() noexcept {
    if (!g_ready) {
        Arena_Options options{};
        options.backing = HEAP_ALLOCATOR;
        init(&g_arena, options);
        g_ready = g_arena.head != nullptr;
    }
    NOSTD_ASSERT(g_ready, "Failed to create temporary storage!");
    return &g_arena;
}

} // namespace

void init_temporary_storage(Arena_Options options) noexcept {
    NOSTD_ASSERT(!g_ready, "Temporary storage is already initialized!");
    options.backing = HEAP_ALLOCATOR;
    init(&g_arena, options);
    g_ready = g_arena.head != nullptr;
    NOSTD_ASSERT(g_ready, "Failed to create temporary storage!");
}

void destroy_temporary_storage() noexcept {
    NOSTD_ASSERT(g_ready, "Thread has no temporary storage!");
    destroy(&g_arena);
    g_ready = false;
}

void reset_temporary_storage() noexcept { reset(ensure_temporary_storage()); }

void rewind_temporary_storage(Arena_Mark mark) noexcept {
    NOSTD_ASSERT(g_ready, "Thread has no temporary storage!");
    rewind(&g_arena, mark);
}

void *allocate_temporary(usize size, usize alignment) noexcept {
    return allocate(ensure_temporary_storage(), size, alignment);
}

bool has_temporary_storage() noexcept { return g_ready; }

Arena *get_temporary_storage() noexcept {
    if (!g_ready) return nullptr;
    return &g_arena;
}

Arena_Mark get_temporary_mark() noexcept { return get_mark(*ensure_temporary_storage()); }

void *temporary_allocator_proc(
        Allocator_Mode mode,
        usize size,
        usize old_size,
        usize alignment,
        void *old_memory,
        [[maybe_unused]] void *data) noexcept {
    if (mode == Allocator_Mode::GET_CAPS) {
        return detail::caps_pointer(
                Allocator_Caps::FREE_ALL | Allocator_Caps::RESIZE_IN_PLACE | Allocator_Caps::MULTIPLE_THREADS);
    }
    return arena_allocator_proc(mode, size, old_size, alignment, old_memory, ensure_temporary_storage());
}

} // namespace nostd
