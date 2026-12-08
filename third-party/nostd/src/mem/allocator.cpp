#include <nostd/mem/allocator.hpp>

#include <nostd/assert.hpp>
#include <nostd/mem/aligned_alloc.hpp>

namespace nostd {

namespace {

thread_local Allocator g_allocator = HEAP_ALLOCATOR;

} // namespace

Allocator set_allocator(Allocator allocator) noexcept {
    NOSTD_ASSERT(is_valid(allocator));

    Allocator previous = g_allocator;
    g_allocator        = allocator;
    return previous;
}

void reset_allocator() noexcept {
    g_allocator = HEAP_ALLOCATOR;
}

namespace detail {

Allocator get_thread_allocator() noexcept {
    return g_allocator;
}

} // namespace detail

} // namespace nostd
