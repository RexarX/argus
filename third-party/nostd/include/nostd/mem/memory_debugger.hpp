#pragma once

#include <nostd/array.hpp>
#include <nostd/assert.hpp>
#include <nostd/spin_lock.hpp>
#include <nostd/hash_table.hpp>
#include <nostd/mem/allocator.hpp>
#include <nostd/platform.hpp>
#include <nostd/stack_trace.hpp>
#include <nostd/types.hpp>

namespace nostd {

struct Memory_Debugger;

// Fields only. Several of these can share one debugger, which is how a free
// through the wrong allocator is detected. The inner allocator must not call
// back into the same debugger.
struct Tracked_Allocator {
    Memory_Debugger *debugger = nullptr;
    Allocator inner;
};

struct Allocation_Record {
    usize size               = 0;
    usize alignment          = 0;
    u64 sequence             = 0;
    u64 trace_hash           = 0;
    Tracked_Allocator *owner = nullptr;
    bool not_a_leak          = false;
};

struct Memory_Debugger_Options {
    bool capture_stack_traces = true;
    u32 skip_frames           = 0;
    usize freed_history       = 1024;
    bool break_on_error       = true;
    // 0 disables the breakpoint. 1 is the first successful allocation.
    u64 break_on_sequence     = 0;
};

struct Memory_Debugger_Stats {
    usize live_count        = 0;
    usize live_bytes        = 0;
    usize peak_bytes        = 0;
    usize total_allocations = 0;
    usize error_count       = 0;
};

struct Leak_Summary {
    usize count = 0;
    usize bytes = 0;
    Stack_Trace trace;
};

struct Leak_Report {
    Array<Leak_Summary> summaries;
    usize count = 0;
    usize bytes = 0;
};

struct Freed_Record {
    uptr address             = 0;
    usize size               = 0;
    u64 sequence             = 0;
    u64 trace_hash           = 0;
    Tracked_Allocator *owner = nullptr;
};

// Tracks every block that passes through a Tracked_Allocator. Its own tables
// allocate from the heap, never from the allocator being watched.
struct Memory_Debugger {
    Memory_Debugger_Options options;
    Spin_Lock lock;

    Hash_Table<uptr, Allocation_Record> live;
    Hash_Table<u64, Stack_Trace> traces;

    Freed_Record *freed  = nullptr;
    usize freed_capacity = 0;
    usize freed_count    = 0;
    usize freed_next     = 0;

    usize live_bytes        = 0;
    usize peak_bytes        = 0;
    usize total_allocations = 0;
    usize error_count       = 0;
    u64 next_sequence       = 0;
};

NOSTD_API void init(Memory_Debugger *debugger, Memory_Debugger_Options options = {}) noexcept;
NOSTD_API void destroy(Memory_Debugger *debugger) noexcept;

[[nodiscard]] NOSTD_API void *memory_debugger_allocator_proc(
        Allocator_Mode mode,
        usize size,
        usize old_size,
        usize alignment,
        void *old_memory,
        void *data) noexcept;

[[nodiscard]] constexpr Allocator to_allocator(Tracked_Allocator *tracked) noexcept {
    NOSTD_ASSERT(tracked != nullptr);
    return {.proc = memory_debugger_allocator_proc, .data = tracked};
}

NOSTD_API void mark_as_not_leak(Memory_Debugger *debugger, void *memory) noexcept;
NOSTD_API void mark_live_allocations_as_not_leaks(Memory_Debugger *debugger) noexcept;

[[nodiscard]] NOSTD_API Leak_Report create_leak_report(
        Memory_Debugger *debugger,
        Allocator allocator = get_allocator()) noexcept;
NOSTD_API void destroy(Leak_Report *report) noexcept;
NOSTD_API void print_leak_report(const Leak_Report &report) noexcept;

[[nodiscard]] NOSTD_API Memory_Debugger_Stats get_memory_debugger_stats(Memory_Debugger *debugger) noexcept;

} // namespace nostd
