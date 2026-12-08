#include <nostd/mem/memory_debugger.hpp>

#include <nostd/mem/aligned_alloc.hpp>
#include <nostd/panic.hpp>
#include <nostd/platform.hpp>
#include <nostd/print.hpp>
#include <nostd/sort.hpp>
#include <nostd/string.hpp>

namespace nostd {

namespace {

struct Leak_Bytes_Descending {
    [[nodiscard]] constexpr bool operator()(const Leak_Summary &left, const Leak_Summary &right) const noexcept {
        if (left.bytes != right.bytes) return left.bytes > right.bytes;
        return left.count > right.count;
    }
};

struct Leak_Snapshot {
    usize size = 0;
    Stack_Trace trace;
};

void remember_trace(Memory_Debugger *debugger, const Stack_Trace &trace) noexcept {
    if (trace.count == 0) return;
    if (contains(debugger->traces, trace.hash)) return;
    add(&debugger->traces, trace.hash, trace);
}

[[nodiscard]] Stack_Trace trace_for(Memory_Debugger *debugger, u64 hash) noexcept {
    if (hash == 0) return {};
    const Stack_Trace *stored = find(&debugger->traces, hash);
    if (stored == nullptr) return {};
    return *stored;
}

[[nodiscard]] Freed_Record *find_freed(Memory_Debugger *debugger, uptr address) noexcept {
    if (debugger->freed == nullptr || debugger->freed_count == 0) return nullptr;
    const usize count = debugger->freed_count < debugger->freed_capacity ? debugger->freed_count : debugger->freed_capacity;
    for (usize index = 0; index < count; index += 1) {
        if (debugger->freed[index].address == address) return debugger->freed + index;
    }
    return nullptr;
}

void remember_freed(Memory_Debugger *debugger, const Allocation_Record &record, uptr address) noexcept {
    if (debugger->freed == nullptr || debugger->freed_capacity == 0) return;
    Freed_Record &slot = debugger->freed[debugger->freed_next];
    slot.address    = address;
    slot.size       = record.size;
    slot.sequence   = record.sequence;
    slot.trace_hash = record.trace_hash;
    slot.owner      = record.owner;
    debugger->freed_next = (debugger->freed_next + 1) % debugger->freed_capacity;
    if (debugger->freed_count < debugger->freed_capacity) debugger->freed_count += 1;
}

void forget_freed(Memory_Debugger *debugger, uptr address) noexcept {
    Freed_Record *slot = find_freed(debugger, address);
    if (slot == nullptr) return;
    slot->address = 0;
}

void write_trace(const Stack_Trace &trace) noexcept {
    String text = to_string(trace);
    print(STDERR, "%", text);
    destroy(&text);
}

void report_error(
        Memory_Debugger *debugger,
        const char *kind,
        uptr address,
        const Allocation_Record *record) noexcept {
    debugger->error_count += 1;
    const bool should_break = debugger->options.break_on_error;
    Stack_Trace current{};
    if (debugger->options.capture_stack_traces) {
        current = capture_stack_trace(debugger->options.skip_frames + 1u);
    }
    const Stack_Trace allocated = record == nullptr ? Stack_Trace{} : trace_for(debugger, record->trace_hash);

    print(STDERR, "Memory debugger: %\n", kind);
    print(STDERR, "  address %\n", as_hex(address));
    if (record != nullptr) {
        print(STDERR, "  size % sequence %\n", record->size, record->sequence);
    }
    print(STDERR, "  now:\n");
    write_trace(current);
    if (record != nullptr && allocated.count != 0) {
        print(STDERR, "  allocated at:\n");
        write_trace(allocated);
    }
    if (should_break) NOSTD_DEBUG_BREAK();
}

void drop_live(Memory_Debugger *debugger, uptr address, const Allocation_Record &record) noexcept {
    if (debugger->live_bytes >= record.size) debugger->live_bytes -= record.size;
    else debugger->live_bytes = 0;
    remove(&debugger->live, address);
}

void note_live_bytes(Memory_Debugger *debugger, usize size) noexcept {
    debugger->live_bytes += size;
    if (debugger->live_bytes > debugger->peak_bytes) debugger->peak_bytes = debugger->live_bytes;
}

[[nodiscard]] Stack_Trace capture_for(Memory_Debugger *debugger) noexcept {
    if (!debugger->options.capture_stack_traces) return {};
    const Stack_Trace trace = capture_stack_trace(debugger->options.skip_frames + 1u);
    remember_trace(debugger, trace);
    return trace;
}

void *track_allocate(Memory_Debugger *debugger, Tracked_Allocator *tracked, usize size, usize alignment) noexcept {
    if (size == 0) [[unlikely]] {
        return nullptr;
    }

    void *memory = allocate_uninitialized(tracked->inner, size, alignment);
    if (memory == nullptr) [[unlikely]] {
        return nullptr;
    }

    const uptr address = reinterpret_cast<uptr>(memory);
    forget_freed(debugger, address);

    Allocation_Record record{};
    record.size      = size;
    record.alignment = alignment;
    record.owner     = tracked;
    debugger->total_allocations += 1;
    debugger->next_sequence += 1;
    record.sequence = debugger->next_sequence;
    const Stack_Trace trace = capture_for(debugger);
    record.trace_hash       = trace.hash;

    if (Allocation_Record *existing = find(&debugger->live, address)) {
        report_error(debugger, "allocation returned an address that is already live", address, existing);
        if (debugger->live_bytes >= existing->size) debugger->live_bytes -= existing->size;
        else debugger->live_bytes = 0;
        *existing = record;
    } else {
        add(&debugger->live, address, record);
    }
    note_live_bytes(debugger, size);

    if (debugger->options.break_on_sequence != 0 && record.sequence == debugger->options.break_on_sequence) {
        NOSTD_DEBUG_BREAK();
    }
    return memory;
}

void track_free(Memory_Debugger *debugger, Tracked_Allocator *tracked, void *memory) noexcept {
    if (memory == nullptr) return;

    const uptr address = reinterpret_cast<uptr>(memory);
    Allocation_Record *record = find(&debugger->live, address);
    if (record == nullptr) {
        if (find_freed(debugger, address) != nullptr) {
            const Freed_Record *previous = find_freed(debugger, address);
            Allocation_Record stale{};
            stale.size       = previous->size;
            stale.sequence   = previous->sequence;
            stale.trace_hash = previous->trace_hash;
            stale.owner      = previous->owner;
            report_error(debugger, "double free", address, &stale);
        } else {
            report_error(debugger, "free of unknown memory", address, nullptr);
        }
        return;
    }

    if (record->owner != tracked) {
        report_error(debugger, "free used a different allocator than the allocation", address, record);
        return;
    }

    const Allocation_Record saved = *record;
    drop_live(debugger, address, saved);
    remember_freed(debugger, saved, address);
    free(tracked->inner, memory);
}

void *track_resize(
        Memory_Debugger *debugger,
        Tracked_Allocator *tracked,
        void *memory,
        usize old_size,
        usize new_size,
        usize alignment) noexcept {
    if (memory == nullptr) [[unlikely]] {
        return track_allocate(debugger, tracked, new_size, alignment);
    }
    if (new_size == 0) [[unlikely]] {
        track_free(debugger, tracked, memory);
        return nullptr;
    }

    const uptr address = reinterpret_cast<uptr>(memory);
    Allocation_Record *record = find(&debugger->live, address);
    if (record == nullptr) {
        report_error(debugger, "resize of unknown memory", address, nullptr);
        return nullptr;
    }
    if (record->owner != tracked) {
        report_error(debugger, "resize used a different allocator than the allocation", address, record);
        return nullptr;
    }
    if (record->size != old_size) {
        report_error(debugger, "resize old size does not match the allocation", address, record);
        return nullptr;
    }

    void *resized = resize(tracked->inner, memory, old_size, new_size, alignment);
    if (resized == nullptr) [[unlikely]] {
        return nullptr;
    }

    Allocation_Record updated = *record;
    updated.size              = new_size;
    updated.alignment         = alignment;
    const uptr next           = reinterpret_cast<uptr>(resized);
    if (next != address) {
        drop_live(debugger, address, *record);
        forget_freed(debugger, next);
        add(&debugger->live, next, updated);
    } else {
        if (debugger->live_bytes >= record->size) debugger->live_bytes -= record->size;
        else debugger->live_bytes = 0;
        record->size      = new_size;
        record->alignment = alignment;
    }
    note_live_bytes(debugger, new_size);
    return resized;
}

void track_free_all(Memory_Debugger *debugger, Tracked_Allocator *tracked) noexcept {
    free_all(tracked->inner);

    usize index = 0;
    while (index < debugger->live.entries.size) {
        const Hash_Table_Entry<uptr, Allocation_Record> &entry = debugger->live.entries.data[index];
        if (entry.value.owner != tracked) {
            index += 1;
            continue;
        }
        if (debugger->live_bytes >= entry.value.size) debugger->live_bytes -= entry.value.size;
        else debugger->live_bytes = 0;
        const uptr key = entry.key;
        remove(&debugger->live, key);
    }
}

} // namespace

void init(Memory_Debugger *debugger, Memory_Debugger_Options options) noexcept {
    NOSTD_ASSERT(debugger != nullptr);
    NOSTD_ASSERT(debugger->live.entries.data == nullptr, "Memory debugger is already initialized!");

    debugger->options           = options;
    debugger->lock              = {};
    debugger->freed             = nullptr;
    debugger->freed_capacity    = 0;
    debugger->freed_count       = 0;
    debugger->freed_next        = 0;
    debugger->live_bytes        = 0;
    debugger->peak_bytes        = 0;
    debugger->total_allocations = 0;
    debugger->error_count       = 0;
    debugger->next_sequence     = 0;
    init_with_allocator(&debugger->live, HEAP_ALLOCATOR);
    init_with_allocator(&debugger->traces, HEAP_ALLOCATOR);

    if (options.freed_history == 0) return;
    debugger->freed = allocate_array<Freed_Record>(HEAP_ALLOCATOR, options.freed_history);
    if (debugger->freed == nullptr) [[unlikely]] {
        NOSTD_PANIC("Memory debugger allocation failed!");
    }
    debugger->freed_capacity = options.freed_history;
}

void destroy(Memory_Debugger *debugger) noexcept {
    NOSTD_ASSERT(debugger != nullptr);

    destroy(&debugger->live);
    destroy(&debugger->traces);
    free(HEAP_ALLOCATOR, debugger->freed);
    debugger->freed          = nullptr;
    debugger->freed_capacity = 0;
    debugger->freed_count    = 0;
    debugger->freed_next     = 0;
}

void *memory_debugger_allocator_proc(
        Allocator_Mode mode,
        usize size,
        usize old_size,
        usize alignment,
        void *old_memory,
        void *data) noexcept {
    auto *tracked = static_cast<Tracked_Allocator *>(data);
    NOSTD_ASSERT(tracked != nullptr);
    NOSTD_ASSERT(tracked->debugger != nullptr);
    if (mode == Allocator_Mode::GET_CAPS) {
        return tracked->inner.proc(mode, size, old_size, alignment, old_memory, tracked->inner.data);
    }

    Memory_Debugger *debugger = tracked->debugger;
    lock(&debugger->lock);
    void *result = nullptr;
    switch (mode) {
        using enum Allocator_Mode;
        case ALLOCATE: result = track_allocate(debugger, tracked, size, alignment); break;
        case RESIZE:   result = track_resize(debugger, tracked, old_memory, old_size, size, alignment); break;
        case FREE:     track_free(debugger, tracked, old_memory); break;
        case FREE_ALL: track_free_all(debugger, tracked); break;
        case GET_CAPS: break;
    }
    unlock(&debugger->lock);
    return result;
}

void mark_as_not_leak(Memory_Debugger *debugger, void *memory) noexcept {
    NOSTD_ASSERT(debugger != nullptr);
    if (memory == nullptr) return;

    lock(&debugger->lock);
    Allocation_Record *record = find(&debugger->live, reinterpret_cast<uptr>(memory));
    if (record != nullptr) record->not_a_leak = true;
    unlock(&debugger->lock);
}

void mark_live_allocations_as_not_leaks(Memory_Debugger *debugger) noexcept {
    NOSTD_ASSERT(debugger != nullptr);

    lock(&debugger->lock);
    for (usize index = 0; index < debugger->live.entries.size; index += 1) {
        debugger->live.entries.data[index].value.not_a_leak = true;
    }
    unlock(&debugger->lock);
}

Leak_Report create_leak_report(Memory_Debugger *debugger, Allocator allocator) noexcept {
    NOSTD_ASSERT(debugger != nullptr);
    NOSTD_ASSERT(is_valid(allocator));

    lock(&debugger->lock);
    usize leaks = 0;
    for (usize index = 0; index < debugger->live.entries.size; index += 1) {
        if (!debugger->live.entries.data[index].value.not_a_leak) leaks += 1;
    }

    Leak_Snapshot *snapshots = nullptr;
    if (leaks != 0) {
        snapshots = allocate_array<Leak_Snapshot>(HEAP_ALLOCATOR, leaks);
        if (snapshots == nullptr) [[unlikely]] {
            unlock(&debugger->lock);
            NOSTD_PANIC("Memory debugger allocation failed!");
        }
    }

    usize filled = 0;
    for (usize index = 0; index < debugger->live.entries.size; index += 1) {
        const auto &entry = debugger->live.entries.data[index];
        if (entry.value.not_a_leak) continue;
        snapshots[filled].size  = entry.value.size;
        snapshots[filled].trace = trace_for(debugger, entry.value.trace_hash);
        filled += 1;
    }
    unlock(&debugger->lock);

    Leak_Report report{};
    init(&report.summaries, 0, allocator);
    Hash_Table<u64, u32> groups{};
    init_with_allocator(&groups, allocator);

    for (usize index = 0; index < filled; index += 1) {
        report.count += 1;
        report.bytes += snapshots[index].size;
        const u64 hash = snapshots[index].trace.hash;
        if (u32 *slot = find(&groups, hash)) {
            Leak_Summary &summary = report.summaries.data[*slot];
            summary.count += 1;
            summary.bytes += snapshots[index].size;
            continue;
        }

        Leak_Summary summary{};
        summary.count = 1;
        summary.bytes = snapshots[index].size;
        summary.trace = snapshots[index].trace;
        const u32 slot = static_cast<u32>(report.summaries.size);
        append(&report.summaries, summary);
        add(&groups, hash, slot);
    }

    destroy(&groups);
    free(HEAP_ALLOCATOR, snapshots);
    if (report.summaries.size > 1) sort(&report.summaries, Leak_Bytes_Descending{}, allocator);
    return report;
}

void destroy(Leak_Report *report) noexcept {
    NOSTD_ASSERT(report != nullptr);

    destroy(&report->summaries);
    report->count = 0;
    report->bytes = 0;
}

void print_leak_report(const Leak_Report &report) noexcept {
    print(STDERR, "Leaks: % allocations, % bytes, % sites\n", report.count, report.bytes, report.summaries.size);
    for (usize index = 0; index < report.summaries.size; index += 1) {
        const Leak_Summary &summary = report.summaries.data[index];
        print(STDERR, "  % bytes in % allocations\n", summary.bytes, summary.count);
        write_trace(summary.trace);
    }
}

Memory_Debugger_Stats get_memory_debugger_stats(Memory_Debugger *debugger) noexcept {
    NOSTD_ASSERT(debugger != nullptr);

    lock(&debugger->lock);
    Memory_Debugger_Stats stats{};
    stats.live_count        = debugger->live.entries.size;
    stats.live_bytes        = debugger->live_bytes;
    stats.peak_bytes        = debugger->peak_bytes;
    stats.total_allocations = debugger->total_allocations;
    stats.error_count       = debugger->error_count;
    unlock(&debugger->lock);
    return stats;
}

} // namespace nostd
