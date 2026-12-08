#include <nostd/stack_trace.hpp>

#include <nostd/hash.hpp>
#include <nostd/mem/common.hpp>
#include <nostd/mem/temporary_storage.hpp>
#include <nostd/panic.hpp>

#if NOSTD_OS_POSIX

#include <dlfcn.h>
#include <execinfo.h>

namespace nostd {

namespace {

[[nodiscard]] String_View copy_temporary(const char *text) noexcept {
    if (text == nullptr || text[0] == '\0') return {};

    usize size = 0;
    while (text[size] != '\0') {
        size += 1;
    }

    auto *buffer = static_cast<char *>(allocate_temporary(size + 1));
    if (buffer == nullptr) [[unlikely]] {
        NOSTD_PANIC("Temporary allocation failed!");
    }
    copy_memory(buffer, text, size);
    buffer[size] = '\0';
    return create_string_view(buffer, size);
}

[[nodiscard]] String_View module_tail(String_View path) noexcept {
    usize split = path.size;
    for (usize index = 0; index < path.size; index += 1) {
        if (path.data[index] == '/') split = index;
    }
    if (split == path.size || split + 1 >= path.size) return path;
    return slice(path, split + 1);
}

} // namespace

Stack_Trace capture_stack_trace(u32 skip) noexcept {
    constexpr int CAPTURE_LIMIT = 64;
    void *frames[CAPTURE_LIMIT] = {};
    const int count = backtrace(frames, CAPTURE_LIMIT);

    Stack_Trace trace{};
    u64 mixed = FNV_64_OFFSET_BIAS;
    const u32 drop = skip + 1u;
    for (int index = 0; index < count; index += 1) {
        if (static_cast<u32>(index) < drop) continue;
        if (trace.count >= STACK_TRACE_MAX_FRAMES) break;
        void *frame                    = frames[index];
        trace.frames[trace.count]      = frame;
        mixed                          = fnv1a_hash(static_cast<u64>(reinterpret_cast<uptr>(frame)), mixed);
        trace.count += 1;
    }
    trace.hash = trace.count == 0 ? 0 : mixed;
    return trace;
}

Stack_Frame_Info describe_stack_frame(void *address) noexcept {
    Stack_Frame_Info info{};
    if (address == nullptr) return info;

    Dl_info resolved{};
    if (dladdr(address, &resolved) == 0) return info;

    info.function = copy_temporary(resolved.dli_sname);
    info.module   = module_tail(copy_temporary(resolved.dli_fname));
    const void *base = resolved.dli_saddr != nullptr ? resolved.dli_saddr : resolved.dli_fbase;
    if (base != nullptr && reinterpret_cast<uptr>(address) >= reinterpret_cast<uptr>(base)) {
        info.offset = static_cast<usize>(reinterpret_cast<uptr>(address) - reinterpret_cast<uptr>(base));
    }
    return info;
}

} // namespace nostd

#endif
