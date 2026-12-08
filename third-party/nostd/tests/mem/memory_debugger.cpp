#include <nostd/mem/aligned_alloc.hpp>
#include <nostd/mem/memory_debugger.hpp>

#include "../check.hpp"

using namespace nostd;

void test_memory_debugger() {
    Memory_Debugger debugger{};
    Memory_Debugger_Options options{};
    options.break_on_error       = false;
    options.capture_stack_traces = true;
    options.freed_history        = 16;
    init(&debugger, options);

    Tracked_Allocator tracked{};
    tracked.debugger = &debugger;
    tracked.inner    = HEAP_ALLOCATOR;
    Allocator allocator = to_allocator(&tracked);

    void *block = allocate(allocator, 32);
    CHECK(block != nullptr);
    const Memory_Debugger_Stats after_alloc = get_memory_debugger_stats(&debugger);
    CHECK(after_alloc.live_count == 1);
    CHECK(after_alloc.live_bytes == 32);
    CHECK(after_alloc.total_allocations == 1);

    Leak_Report leaks = create_leak_report(&debugger, HEAP_ALLOCATOR);
    CHECK(leaks.count == 1);
    CHECK(leaks.bytes == 32);
    CHECK(leaks.summaries.size == 1);
    CHECK(leaks.summaries[0].trace.count > 0);
    destroy(&leaks);

    mark_as_not_leak(&debugger, block);
    leaks = create_leak_report(&debugger, HEAP_ALLOCATOR);
    CHECK(leaks.count == 0);
    destroy(&leaks);
    mark_live_allocations_as_not_leaks(&debugger);

    free(allocator, block);
    const Memory_Debugger_Stats after_free = get_memory_debugger_stats(&debugger);
    CHECK(after_free.live_count == 0);
    CHECK(after_free.error_count == 0);

    block = allocate(allocator, 16);
    free(allocator, block);
    free(allocator, block);
    CHECK(get_memory_debugger_stats(&debugger).error_count == 1);

    Tracked_Allocator other{};
    other.debugger = &debugger;
    other.inner    = HEAP_ALLOCATOR;
    void *owned = allocate(allocator, 8);
    free(to_allocator(&other), owned);
    CHECK(get_memory_debugger_stats(&debugger).error_count == 2);
    CHECK(get_memory_debugger_stats(&debugger).live_count == 1);
    free(allocator, owned);
    CHECK(get_memory_debugger_stats(&debugger).live_count == 0);

    free(allocator, reinterpret_cast<void *>(static_cast<uptr>(0x8)));
    CHECK(get_memory_debugger_stats(&debugger).error_count == 3);

    leaks = create_leak_report(&debugger, HEAP_ALLOCATOR);
    CHECK(leaks.count == 0);
    destroy(&leaks);
    destroy(&debugger);
}
