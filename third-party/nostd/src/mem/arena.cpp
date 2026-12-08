#include <nostd/mem/arena.hpp>

#include <nostd/assert.hpp>
#include <nostd/checked.hpp>
#include <nostd/mem/common.hpp>
#include <nostd/panic.hpp>
#include <nostd/types.hpp>

namespace nostd {

namespace {

constexpr usize ARENA_ROUND_GRANULARITY = 4096;
constexpr usize ARENA_SHRINK_FACTOR     = 4;

[[nodiscard]] constexpr usize pick_larger(usize left, usize right) noexcept {
    return left > right ? left : right;
}

[[nodiscard]] u8 *get_block_data(Arena_Block *block) noexcept {
    return reinterpret_cast<u8 *>(block) + sizeof(Arena_Block);
}

void scrub(const Arena &arena, u8 *begin, u8 *end) noexcept {
    if (begin == nullptr || begin >= end) [[unlikely]] {
        return;
    }

    const auto size = static_cast<usize>(end - begin);
    unpoison_memory(begin, size);
    if (arena.options.poison_on_reset) {
        fill_poison(begin, size);
    }
    poison_memory(begin, size);
}

void set_cursor(Arena *arena) noexcept {
    arena->ptr = get_block_data(arena->head);
    arena->end = arena->ptr + arena->head->capacity;
}

[[nodiscard]] Arena_Block *create_block(Arena *arena, usize capacity) noexcept {
    usize bytes = 0;
    if (!try_add(&bytes, sizeof(Arena_Block), capacity)) [[unlikely]] {
        return nullptr;
    }

    void *memory = allocate_uninitialized(arena->options.backing, bytes, DEFAULT_ALIGNMENT);
    if (memory == nullptr) [[unlikely]] {
        return nullptr;
    }

    auto *block      = static_cast<Arena_Block *>(memory);
    block->next      = nullptr;
    block->capacity  = capacity;
    arena->block_count += 1;
    arena->capacity_total += capacity;
    scrub(*arena, get_block_data(block), get_block_data(block) + capacity);
    return block;
}

void destroy_block(Arena *arena, Arena_Block *block) noexcept {
    unpoison_memory(get_block_data(block), block->capacity);
    arena->block_count -= 1;
    arena->capacity_total -= block->capacity;
    free(arena->options.backing, static_cast<void *>(block));
}

void free_chain(Arena *arena, Arena_Block *head) noexcept {
    while (head != nullptr) {
        Arena_Block *next = head->next;
        destroy_block(arena, head);
        head = next;
    }
}

[[nodiscard]] Arena_Block *take_spare(Arena *arena, usize needed) noexcept {
    while (arena->spare != nullptr && arena->spare->capacity < needed) {
        Arena_Block *block = arena->spare;
        arena->spare       = block->next;
        destroy_block(arena, block);
    }

    Arena_Block *block = arena->spare;
    if (block != nullptr) {
        arena->spare = block->next;
        block->next  = nullptr;
    }
    return block;
}

[[nodiscard]] usize next_block_capacity(const Arena &arena, usize needed) noexcept {
    if (arena.options.growth != Arena_Growth::GEOMETRIC) return 0;

    const usize current = arena.head->capacity;
    usize grown         = 0;
    if (!try_multiply(&grown, current, usize{2})) [[unlikely]] {
        grown = USIZE_MAX;
    }
    if (grown < needed) grown = needed;

    const usize max_capacity = arena.options.max_capacity;
    if (needed <= max_capacity && grown > max_capacity) grown = max_capacity;
    if (grown < needed) grown = needed;
    return grown;
}

void consolidate_to(Arena *arena, usize capacity) noexcept {
    const bool single = arena->head->next == nullptr && arena->spare == nullptr;
    if (single && arena->head->capacity == capacity) return;

    Arena_Block *fresh = create_block(arena, capacity);
    if (fresh == nullptr) [[unlikely]] {
        free_chain(arena, arena->head->next);
        arena->head->next = nullptr;
        free_chain(arena, arena->spare);
        arena->spare = nullptr;
        return;
    }

    free_chain(arena, arena->head);
    free_chain(arena, arena->spare);
    arena->spare = nullptr;
    arena->head  = fresh;
}

[[nodiscard]] void *try_bump(Arena *arena, usize size, usize alignment) noexcept {
    const uptr address = reinterpret_cast<uptr>(arena->ptr);
    const uptr mask    = static_cast<uptr>(alignment - 1);
    if (address > UPTR_MAX - mask) [[unlikely]] {
        return nullptr;
    }

    const uptr aligned   = (address + mask) & ~mask;
    const auto padding   = static_cast<usize>(aligned - address);
    const auto remaining = static_cast<usize>(arena->end - arena->ptr);
    if (padding > remaining || size > remaining - padding) return nullptr;

    u8 *result = arena->ptr + padding;
    arena->ptr = result + size;
    unpoison_memory(result, size);
    return result;
}

[[nodiscard]] void *allocate_slow(Arena *arena, usize size, usize alignment) noexcept {
    usize needed = 0;
    if (!try_add(&needed, size, alignment)) [[unlikely]] {
        return nullptr;
    }

    Arena_Block *block = take_spare(arena, needed);
    if (block == nullptr) {
        const usize capacity = next_block_capacity(*arena, needed);
        if (capacity == 0) return nullptr;
        block = create_block(arena, capacity);
        if (block == nullptr) [[unlikely]] {
            return nullptr;
        }
    }

    arena->retired_bytes += static_cast<usize>(arena->ptr - get_block_data(arena->head));
    block->next = arena->head;
    arena->head = block;
    set_cursor(arena);
    return try_bump(arena, size, alignment);
}

[[nodiscard]] bool is_tail(const Arena &arena, void *memory, usize size) noexcept {
    if (memory == nullptr || arena.head == nullptr || arena.ptr == nullptr) [[unlikely]] {
        return false;
    }

    auto *bytes = static_cast<u8 *>(memory);
    u8 *data    = get_block_data(arena.head);
    if (bytes < data || bytes > arena.ptr) return false;
    if (size > static_cast<usize>(arena.ptr - bytes)) return false;
    return bytes + size == arena.ptr;
}

[[nodiscard]] usize with_slack(usize peak) noexcept {
    const usize slack = peak / 8;
    usize sum         = 0;
    if (!try_add(&sum, peak, slack)) [[unlikely]] {
        return USIZE_MAX;
    }
    return align_forward(sum, ARENA_ROUND_GRANULARITY);
}

[[nodiscard]] void *resize_allocation(
        Arena *arena,
        void *old_memory,
        usize old_size,
        usize new_size,
        usize alignment) noexcept {
    if (old_memory == nullptr) [[unlikely]] {
        return allocate(arena, new_size, alignment);
    }

    u8 *memory = static_cast<u8 *>(old_memory);
    if (is_tail(*arena, old_memory, old_size) && is_aligned(memory, alignment)) {
        if (new_size <= old_size) {
            scrub(*arena, memory + new_size, memory + old_size);
            arena->ptr = memory + new_size;
            return memory;
        }

        const usize extra = new_size - old_size;
        if (extra <= static_cast<usize>(arena->end - arena->ptr)) {
            unpoison_memory(arena->ptr, extra);
            arena->ptr += extra;
            return memory;
        }
    }

    void *fresh = allocate(arena, new_size, alignment);
    if (fresh == nullptr) [[unlikely]] {
        return nullptr;
    }
    copy_memory(fresh, old_memory, old_size < new_size ? old_size : new_size);
    return fresh;
}

} // namespace

void init(Arena *arena, Arena_Options options) noexcept {
    NOSTD_ASSERT(arena != nullptr);
    NOSTD_ASSERT(arena->head == nullptr, "Arena is already initialized!");
    NOSTD_ASSERT(options.initial_capacity != 0);
    NOSTD_ASSERT(options.max_capacity >= options.initial_capacity, "Max capacity (%) must be greater than or equal to initial capacity (%)!", options.max_capacity, options.initial_capacity);
    if (!is_valid(options.backing)) options.backing = HEAP_ALLOCATOR;

    arena->options          = options;
    arena->spare            = nullptr;
    arena->retired_bytes    = 0;
    arena->cycle_peak       = 0;
    arena->high_water       = 0;
    arena->capacity_total   = 0;
    arena->block_count      = 0;
    arena->underused_resets = 0;
    arena->head             = create_block(arena, options.initial_capacity);
    if (arena->head != nullptr) [[likely]] {
        set_cursor(arena);
        return;
    }
    NOSTD_PANIC("Failed to allocate arena block!");
}

void destroy(Arena *arena) noexcept {
    NOSTD_ASSERT(arena != nullptr);

    free_chain(arena, arena->head);
    free_chain(arena, arena->spare);
    arena->head             = nullptr;
    arena->spare            = nullptr;
    arena->ptr              = nullptr;
    arena->end              = nullptr;
    arena->retired_bytes    = 0;
    arena->capacity_total   = 0;
    arena->block_count      = 0;
    arena->underused_resets = 0;
}

void reset(Arena *arena) noexcept {
    NOSTD_ASSERT(arena != nullptr);
    NOSTD_ASSERT(arena->head != nullptr, "Arena is not initialized!");

    if (get_used_bytes(*arena) > arena->cycle_peak) arena->cycle_peak = get_used_bytes(*arena);
    const usize peak = arena->cycle_peak;
    if (peak > arena->high_water) arena->high_water = peak;
    arena->cycle_peak = 0;

    if (arena->head->next != nullptr || arena->spare != nullptr) {
        const usize sized = pick_larger(arena->options.initial_capacity, with_slack(peak));
        consolidate_to(arena, sized);
        arena->underused_resets = 0;
    } else {
        usize scaled          = 0;
        const bool can_shrink = try_multiply(&scaled, peak, ARENA_SHRINK_FACTOR) && scaled < arena->head->capacity;
        if (arena->head->capacity > arena->options.initial_capacity && can_shrink) {
            arena->underused_resets += 1;
            if (arena->underused_resets >= ARENA_SHRINK_AFTER_RESETS) {
                usize doubled = 0;
                if (!try_multiply(&doubled, peak, usize{2})) [[unlikely]] {
                    doubled = USIZE_MAX;
                }
                const usize sized = pick_larger(
                        arena->options.initial_capacity,
                        align_forward(doubled, ARENA_ROUND_GRANULARITY));
                consolidate_to(arena, sized);
                arena->underused_resets = 0;
            }
        } else {
            arena->underused_resets = 0;
        }
    }

    arena->retired_bytes = 0;
    set_cursor(arena);
    scrub(*arena, arena->ptr, arena->end);
}

void rewind(Arena *arena, Arena_Mark mark) noexcept {
    NOSTD_ASSERT(arena != nullptr);
    NOSTD_ASSERT(mark.block != nullptr, "Mark does not belong to an arena!");

    if (arena->head == mark.block) {
        NOSTD_ASSERT(mark.ptr >= get_block_data(arena->head), "Mark is outside its block!");
        NOSTD_ASSERT(mark.ptr <= arena->ptr, "Mark is newer than the current position!");
    }

    if (get_used_bytes(*arena) > arena->cycle_peak) arena->cycle_peak = get_used_bytes(*arena);

    while (arena->head != mark.block) {
        NOSTD_ASSERT(arena->head != nullptr, "Mark does not belong to this arena or was rewound past!");
        Arena_Block *block = arena->head;
        arena->head        = block->next;
        scrub(*arena, get_block_data(block), get_block_data(block) + block->capacity);
        block->next  = arena->spare;
        arena->spare = block;
    }

    arena->ptr           = mark.ptr;
    arena->end           = get_block_data(arena->head) + arena->head->capacity;
    arena->retired_bytes = mark.retired_bytes;
    scrub(*arena, arena->ptr, arena->end);
}

void *allocate(Arena *arena, usize size, usize alignment) noexcept {
    NOSTD_ASSERT(arena != nullptr);
    NOSTD_ASSERT(arena->head != nullptr, "Arena is not initialized!");
    NOSTD_ASSERT(is_power_of_two(alignment), "Alignment (%) must be a power of two!", alignment);

    void *result = try_bump(arena, size, alignment);
    if (result != nullptr) [[likely]] {
        return result;
    }
    return allocate_slow(arena, size, alignment);
}

void *arena_allocator_proc(
        Allocator_Mode mode,
        usize size,
        usize old_size,
        usize alignment,
        void *old_memory,
        void *data) noexcept {
    if (mode == Allocator_Mode::GET_CAPS) {
        return detail::caps_pointer(Allocator_Caps::FREE_ALL | Allocator_Caps::RESIZE_IN_PLACE);
    }

    auto *arena = static_cast<Arena *>(data);
    NOSTD_ASSERT(arena != nullptr);
    switch (mode) {
        using enum Allocator_Mode;
        case ALLOCATE: return allocate(arena, size, alignment);
        case RESIZE:   return resize_allocation(arena, old_memory, old_size, size, alignment);
        case FREE:     return nullptr;
        case FREE_ALL: reset(arena); return nullptr;
        case GET_CAPS: return detail::caps_pointer(Allocator_Caps::FREE_ALL | Allocator_Caps::RESIZE_IN_PLACE);
    }
    return nullptr;
}

usize get_used_bytes(const Arena &arena) noexcept {
    NOSTD_ASSERT(arena.head != nullptr, "Arena is not initialized!");
    return arena.retired_bytes + static_cast<usize>(arena.ptr - get_block_data(arena.head));
}

Arena_Stats get_stats(const Arena &arena) noexcept {
    const usize used = get_used_bytes(arena);
    return {
        .used        = used,
        .high_water  = pick_larger(arena.high_water, pick_larger(arena.cycle_peak, used)),
        .capacity    = arena.capacity_total,
        .block_count = arena.block_count
    };
}

} // namespace nostd
