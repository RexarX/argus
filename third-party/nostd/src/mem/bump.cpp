#include <nostd/mem/bump.hpp>

#include <nostd/assert.hpp>
#include <nostd/types.hpp>
#include <nostd/mem/common.hpp>

namespace nostd {

namespace {

[[nodiscard]] void *resize_allocation(
        Bump *bump,
        void *old_memory,
        usize old_size,
        usize new_size,
        usize alignment) noexcept {
    if (old_memory == nullptr) [[unlikely]] {
        return allocate(bump, new_size, alignment);
    }

    u8 *memory = static_cast<u8 *>(old_memory);
    const bool tail = bump->last != nullptr && memory == bump->last && old_size == bump->last_size &&
                      bump->storage + bump->offset == bump->last + bump->last_size;
    if (tail && is_aligned(memory, alignment)) {
        const auto start = static_cast<usize>(memory - bump->storage);
        if (start <= bump->capacity && new_size <= bump->capacity - start) {
            bump->offset    = start + new_size;
            bump->last_size = new_size;
            return memory;
        }
    }

    void *fresh = allocate(bump, new_size, alignment);
    if (fresh == nullptr) [[unlikely]] {
        return nullptr;
    }
    copy_memory(fresh, old_memory, old_size < new_size ? old_size : new_size);
    return fresh;
}

} // namespace

void init(Bump *bump, void *storage, usize size) noexcept {
    NOSTD_ASSERT(bump != nullptr);
    NOSTD_ASSERT(storage != nullptr);
    NOSTD_ASSERT(size != 0, "Bump storage must be non-zero!");

    bump->storage   = static_cast<u8 *>(storage);
    bump->capacity  = size;
    bump->offset    = 0;
    bump->last      = nullptr;
    bump->last_size = 0;
}

void reset(Bump *bump) noexcept {
    NOSTD_ASSERT(bump != nullptr);

    bump->offset    = 0;
    bump->last      = nullptr;
    bump->last_size = 0;
}

void rewind(Bump *bump, Bump_Mark mark) noexcept {
    NOSTD_ASSERT(bump != nullptr);
    NOSTD_ASSERT(bump->storage != nullptr, "Bump allocator is not initialized!");
    NOSTD_ASSERT(mark.offset <= bump->offset, "Mark is newer than the current position!");
    if (mark.last != nullptr) {
        NOSTD_ASSERT(mark.last >= bump->storage, "Mark does not belong to this bump allocator!");
        NOSTD_ASSERT(mark.last + mark.last_size <= bump->storage + mark.offset);
    }

    bump->offset    = mark.offset;
    bump->last      = mark.last;
    bump->last_size = mark.last_size;
}

void *allocate(Bump *bump, usize size, usize alignment) noexcept {
    NOSTD_ASSERT(bump != nullptr);
    NOSTD_ASSERT(bump->storage != nullptr, "Bump allocator is not initialized!");
    NOSTD_ASSERT(is_power_of_two(alignment), "Alignment (%) must be a power of two!", alignment);
    if (size == 0) [[unlikely]] {
        return nullptr;
    }

    u8 *cursor    = bump->storage + bump->offset;
    void *aligned = align_forward(static_cast<void *>(cursor), alignment);
    if (aligned == nullptr) [[unlikely]] {
        return nullptr;
    }

    u8 *result = static_cast<u8 *>(aligned);
    if (result < bump->storage) [[unlikely]] {
        return nullptr;
    }

    const auto start = static_cast<usize>(result - bump->storage);
    if (start > bump->capacity || size > bump->capacity - start) [[unlikely]] {
        return nullptr;
    }

    bump->offset    = start + size;
    bump->last      = result;
    bump->last_size = size;
    return result;
}

void *bump_allocator_proc(
        Allocator_Mode mode,
        usize size,
        usize old_size,
        usize alignment,
        void *old_memory,
        void *data) noexcept {
    if (mode == Allocator_Mode::GET_CAPS) {
        return detail::caps_pointer(Allocator_Caps::FREE_ALL | Allocator_Caps::RESIZE_IN_PLACE);
    }

    auto *bump = static_cast<Bump *>(data);
    NOSTD_ASSERT(bump != nullptr);
    switch (mode) {
        using enum Allocator_Mode;
        case ALLOCATE: return allocate(bump, size, alignment);
        case RESIZE:   return resize_allocation(bump, old_memory, old_size, size, alignment);
        case FREE:     return nullptr;
        case FREE_ALL: reset(bump); return nullptr;
        case GET_CAPS: return detail::caps_pointer(Allocator_Caps::FREE_ALL | Allocator_Caps::RESIZE_IN_PLACE);
    }
    return nullptr;
}

} // namespace nostd
