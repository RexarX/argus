#include <nostd/mem/virtual_memory.hpp>

#include <nostd/assert.hpp>
#include <nostd/atomic.hpp>
#include <nostd/mem/common.hpp>

#include "../windows_api.hpp"

#if NOSTD_OS_WINDOWS

namespace nostd {

namespace {

// Published once. page_size is stored last so a reader that sees it also sees the granularity.
usize g_page_size              = 0;
usize g_allocation_granularity = 0;

void query_system() noexcept {
    if (atomic_load(&g_page_size, Memory_Order::ACQUIRE) != 0) return;

    windows::System_Info info{};
    GetSystemInfo(&info);
    const usize page        = info.page_size == 0 ? 4096 : info.page_size;
    const usize granularity = info.allocation_granularity == 0 ? 65536 : info.allocation_granularity;
    atomic_store(&g_allocation_granularity, granularity, Memory_Order::RELAXED);
    atomic_store(&g_page_size, page, Memory_Order::RELEASE);
}

[[nodiscard]] usize round_reservation(usize size) noexcept {
    query_system();
    const usize page_size   = atomic_load(&g_page_size, Memory_Order::ACQUIRE);
    const usize granularity = atomic_load(&g_allocation_granularity, Memory_Order::RELAXED);
    const usize page        = page_size > granularity ? page_size : granularity;
    const usize rounded     = align_forward(size, page);
    return rounded == USIZE_MAX ? 0 : rounded;
}

} // namespace

void *reserve_virtual_memory(usize size) noexcept {
    if (size == 0) [[unlikely]] {
        return nullptr;
    }

    const usize bytes = round_reservation(size);
    if (bytes == 0) [[unlikely]] {
        return nullptr;
    }
    return VirtualAlloc(nullptr, bytes, windows::MEM_RESERVE, windows::PAGE_NOACCESS);
}

bool commit_virtual_memory(void *memory, usize size) noexcept {
    NOSTD_ASSERT(memory != nullptr);
    NOSTD_ASSERT(size != 0);
    NOSTD_ASSERT(is_aligned(memory, get_page_size()));

    return VirtualAlloc(memory, size, windows::MEM_COMMIT, windows::PAGE_READWRITE) != nullptr;
}

void decommit_virtual_memory(void *memory, usize size) noexcept {
    if (memory == nullptr || size == 0) [[unlikely]] {
        return;
    }
    VirtualFree(memory, size, windows::MEM_DECOMMIT);
}

void release_virtual_memory(void *memory, [[maybe_unused]] usize size) noexcept {
    if (memory == nullptr) [[unlikely]] {
        return;
    }
    VirtualFree(memory, 0, windows::MEM_RELEASE);
}

usize get_page_size() noexcept {
    query_system();
    return atomic_load(&g_page_size, Memory_Order::ACQUIRE);
}

} // namespace nostd

#endif
