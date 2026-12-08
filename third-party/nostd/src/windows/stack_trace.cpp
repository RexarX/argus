#include <nostd/stack_trace.hpp>

#include <nostd/hash.hpp>
#include <nostd/mem/common.hpp>
#include <nostd/mem/temporary_storage.hpp>
#include <nostd/panic.hpp>
#include <nostd/spin_lock.hpp>

#if NOSTD_OS_WINDOWS

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <dbghelp.h>

#ifdef _MSC_VER
#pragma comment(lib, "dbghelp.lib")
#pragma comment(lib, "ntdll.lib")
#endif

namespace nostd {

namespace {

Spin_Lock g_symbol_lock{};
// Read and written only while g_symbol_lock is held.
bool g_symbols_ready = false;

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
        if (path.data[index] == '\\' || path.data[index] == '/') split = index;
    }
    if (split == path.size || split + 1 >= path.size) return path;
    return slice(path, split + 1);
}

void ensure_symbols() noexcept {
    if (g_symbols_ready) return;
    SymSetOptions(SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS | SYMOPT_LOAD_LINES);
    g_symbols_ready = SymInitialize(GetCurrentProcess(), nullptr, TRUE) != FALSE;
}

} // namespace

Stack_Trace capture_stack_trace(u32 skip) noexcept {
    void *frames[STACK_TRACE_MAX_FRAMES] = {};
    const unsigned short count = RtlCaptureStackBackTrace(
            skip + 1u,
            static_cast<unsigned long>(STACK_TRACE_MAX_FRAMES),
            frames,
            nullptr);

    Stack_Trace trace{};
    trace.count = count;
    u64 mixed   = FNV_64_OFFSET_BIAS;
    for (u32 index = 0; index < count; index += 1) {
        trace.frames[index] = frames[index];
        mixed = fnv1a_hash(static_cast<u64>(reinterpret_cast<uptr>(frames[index])), mixed);
    }
    trace.hash = count == 0 ? 0 : mixed;
    return trace;
}

Stack_Frame_Info describe_stack_frame(void *address) noexcept {
    Stack_Frame_Info info{};
    if (address == nullptr) return info;

    lock(&g_symbol_lock);
    ensure_symbols();

    if (g_symbols_ready) {
        alignas(SYMBOL_INFO) unsigned char storage[sizeof(SYMBOL_INFO) + 256] = {};
        auto *symbol = reinterpret_cast<SYMBOL_INFO *>(storage);
        symbol->SizeOfStruct = sizeof(SYMBOL_INFO);
        symbol->MaxNameLen   = 256;
        DWORD64 displacement = 0;
        if (SymFromAddr(GetCurrentProcess(), reinterpret_cast<DWORD64>(address), &displacement, symbol) != FALSE) {
            info.function = copy_temporary(symbol->Name);
            info.offset   = static_cast<usize>(displacement);
        }

        IMAGEHLP_LINE64 line{};
        line.SizeOfStruct = sizeof(line);
        DWORD line_offset = 0;
        if (SymGetLineFromAddr64(GetCurrentProcess(), reinterpret_cast<DWORD64>(address), &line_offset, &line) != FALSE) {
            info.file = copy_temporary(line.FileName);
            info.line = line.LineNumber;
        }
    }

    HMODULE module = nullptr;
    if (GetModuleHandleExA(
                GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                static_cast<const char *>(address),
                &module) != FALSE) {
        char path[1024] = {};
        const DWORD length = GetModuleFileNameA(module, path, static_cast<DWORD>(sizeof(path)));
        if (length > 0 && length < sizeof(path)) {
            info.module = module_tail(copy_temporary(path));
        }
    }

    unlock(&g_symbol_lock);
    return info;
}

} // namespace nostd

#endif
