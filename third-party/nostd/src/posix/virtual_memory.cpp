#include <nostd/mem/virtual_memory.hpp>

#include <nostd/assert.hpp>
#include <nostd/atomic.hpp>
#include <nostd/mem/common.hpp>
#include <nostd/platform.hpp>

#if NOSTD_OS_POSIX

#include <sys/mman.h>
#include <unistd.h>

#ifndef MAP_ANONYMOUS
#define MAP_ANONYMOUS MAP_ANON
#endif

namespace nostd {

namespace {

// Published once. A later reader loads the value that the first writer stored.
usize g_page_size = 0;

[[nodiscard]] usize page_size() noexcept {
    const usize cached = atomic_load(&g_page_size, Memory_Order::ACQUIRE);
    if (cached != 0) return cached;

    const long page   = sysconf(_SC_PAGESIZE);
    const usize value = page > 0 ? static_cast<usize>(page) : 4096;
    atomic_store(&g_page_size, value, Memory_Order::RELEASE);
    return value;
}

[[nodiscard]] usize round_pages(usize size) noexcept {
    const usize rounded = align_forward(size, page_size());
    return rounded == USIZE_MAX ? 0 : rounded;
}

} // namespace

void *reserve_virtual_memory(usize size) noexcept {
    if (size == 0) [[unlikely]] {
        return nullptr;
    }
    const usize bytes = round_pages(size);
    if (bytes == 0) [[unlikely]] {
        return nullptr;
    }

    int flags = MAP_PRIVATE | MAP_ANONYMOUS;
#if NOSTD_OS_LINUX
    flags |= MAP_NORESERVE;
#endif
    void *memory = mmap(nullptr, bytes, PROT_NONE, flags, -1, 0);
    if (memory == MAP_FAILED) return nullptr;
    return memory;
}

bool commit_virtual_memory(void *memory, usize size) noexcept {
    NOSTD_ASSERT(memory != nullptr);
    NOSTD_ASSERT(size != 0);
    NOSTD_ASSERT(is_aligned(memory, page_size()));

    return mprotect(memory, size, PROT_READ | PROT_WRITE) == 0;
}

void decommit_virtual_memory(void *memory, usize size) noexcept {
    if (memory == nullptr || size == 0) [[unlikely]] {
        return;
    }
#if NOSTD_OS_LINUX
    madvise(memory, size, MADV_DONTNEED);
#else
    madvise(memory, size, MADV_FREE);
#endif
    mprotect(memory, size, PROT_NONE);
}

void release_virtual_memory(void *memory, usize size) noexcept {
    if (memory == nullptr || size == 0) [[unlikely]] {
        return;
    }
    munmap(memory, size);
}

usize get_page_size() noexcept {
    return page_size();
}

} // namespace nostd

#endif
