#include <nostd/mem/aligned_alloc.hpp>

#include <nostd/assert.hpp>
#include <nostd/mem/common.hpp>
#include <nostd/platform.hpp>
#include <nostd/types.hpp>

#if NOSTD_OS_WINDOWS
#include "../windows_api.hpp"
#else
#include <nostd/mem/virtual_memory.hpp>

#include <sys/mman.h>
#endif

namespace nostd {

namespace {

struct Allocation_Header {
    u8 *base    = nullptr;
    usize bytes = 0;
};

[[nodiscard]] Allocation_Header get_allocation_header(const void *memory) noexcept {
    Allocation_Header header{};
    copy_memory(&header, static_cast<const u8 *>(memory) - sizeof(header), sizeof(header));
    return header;
}

void free_allocation(const Allocation_Header &header) noexcept {
#if NOSTD_OS_WINDOWS
    HeapFree(GetProcessHeap(), 0, header.base);
#else
    munmap(header.base, header.bytes);
#endif
}

} // namespace

void *aligned_allocate(usize size, usize alignment) noexcept {
    NOSTD_ASSERT(is_power_of_two(alignment), "Alignment (%) must be a power of two!", alignment);
    if (size == 0) [[unlikely]] {
        return nullptr;
    }

    if (alignment < MAX_FUNDAMENTAL_ALIGNMENT) alignment = MAX_FUNDAMENTAL_ALIGNMENT;
    usize bytes = 0;
    if (!add_sizes(size, sizeof(Allocation_Header), &bytes) || !add_sizes(bytes, alignment - 1, &bytes)) {
        return nullptr;
    }

#if NOSTD_OS_WINDOWS
    auto *base = static_cast<u8 *>(HeapAlloc(GetProcessHeap(), 0, bytes));
    if (base == nullptr) [[unlikely]] return nullptr;
#else
    // shortcut: one mapping per allocation, use a small-block heap if mapping overhead becomes significant.
    bytes = align_forward(bytes, get_page_size());
    if (bytes == USIZE_MAX) [[unlikely]] return nullptr;
    auto *base = static_cast<u8 *>(mmap(nullptr, bytes, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0));
    if (base == MAP_FAILED) [[unlikely]] return nullptr;
#endif

    const Allocation_Header header{.base = base, .bytes = bytes};
    auto *memory = static_cast<u8 *>(align_forward(base + sizeof(header), alignment));
    copy_memory(memory - sizeof(header), &header, sizeof(header));
    return memory;
}

void *aligned_resize(
        void *memory,
        usize old_size,
        usize new_size,
        usize alignment) noexcept {
    NOSTD_ASSERT(is_power_of_two(alignment), "Alignment (%) must be a power of two!", alignment);
    if (new_size == 0) [[unlikely]] {
        aligned_free(memory);
        return nullptr;
    }
    if (memory == nullptr) [[unlikely]] {
        return aligned_allocate(new_size, alignment);
    }

    const Allocation_Header header = get_allocation_header(memory);
    const usize offset             = reinterpret_cast<uptr>(memory) - reinterpret_cast<uptr>(header.base);
    const usize capacity           = header.bytes - offset;
    if (new_size <= capacity && is_aligned(memory, alignment)) return memory;

    void *fresh = aligned_allocate(new_size, alignment);
    if (fresh == nullptr) [[unlikely]] {
        return nullptr;
    }
    const usize available = old_size < capacity ? old_size : capacity;
    copy_memory(fresh, memory, available < new_size ? available : new_size);
    free_allocation(header);
    return fresh;
}

void aligned_free(void *memory) noexcept {
    if (memory == nullptr) [[unlikely]] {
        return;
    }

    free_allocation(get_allocation_header(memory));
}

} // namespace nostd
