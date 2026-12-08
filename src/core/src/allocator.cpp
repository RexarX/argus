#include <argus/allocator.hpp>

#include <nostd/mem/arena.hpp>

#ifdef ARGUS_USE_MIMALLOC
#include <argus/detail/nostd_types.hpp>

#include <mimalloc.h>

#include <nostd/mem/aligned_alloc.hpp>
#include <nostd/mem/common.hpp>
#endif

namespace argus {

#ifdef ARGUS_USE_MIMALLOC
namespace {

void* mimalloc_proc(nostd::Allocator_Mode mode, usize size, usize old_size,
                    usize alignment, void* memory, void*) noexcept {
    switch (mode) {
        using enum nostd::Allocator_Mode;
        case ALLOCATE:
            return mi_malloc_aligned(size, alignment);
        case RESIZE: {
            void* resized = mi_realloc_aligned(memory, size, alignment);
            if (resized != nullptr && size > old_size) {
                nostd::fill_memory(static_cast<u8*>(resized) + old_size, 0,
                                   size - old_size);
            }
            return resized;
        }
        case FREE:
            mi_free(memory);
            return nullptr;
        case GET_CAPS:
            return nostd::detail::caps_pointer(
                nostd::Allocator_Caps::FREE |
                nostd::Allocator_Caps::MULTIPLE_THREADS);
        case FREE_ALL:
            return nullptr;
    }
    return nullptr;
}

}
#endif

#ifdef ARGUS_USE_MIMALLOC
constinit const nostd::Allocator MIMALLOC_ALLOCATOR{.proc = mimalloc_proc};
#else
constinit const nostd::Allocator MIMALLOC_ALLOCATOR = nostd::HEAP_ALLOCATOR;
#endif

namespace {

struct Default_Arena {
    nostd::Arena arena;

    Default_Arena() noexcept {
        nostd::init(&arena, {.initial_capacity = 1024 * 1024, .backing = MIMALLOC_ALLOCATOR});
    }

    ~Default_Arena() { nostd::destroy(&arena); }
};

}

nostd::Allocator get_default_allocator() noexcept {
    thread_local Default_Arena default_arena{};
    return nostd::to_allocator(&default_arena.arena);
}

}
