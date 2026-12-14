#pragma once

#include <nostd/platform.hpp>
#include <nostd/detail/string_view_type.hpp>
#include <nostd/types.hpp>

#if NOSTD_OS_WINDOWS

struct _RTL_SRWLOCK;
struct _RTL_CONDITION_VARIABLE;
struct _RTL_BARRIER;

namespace nostd::windows {

static_assert(sizeof(wchar) == sizeof(char16), "Windows wchar must be UTF-16");

using Handle            = void *;
using Dword             = unsigned long;
using File_Handle       = Handle;
using Thread_Handle     = Handle;
using Semaphore_Handle  = Handle;
using Semaphore_Storage = Handle;

using Mutex              = ::_RTL_SRWLOCK;
using Read_Write_Mutex   = ::_RTL_SRWLOCK;
using Condition_Variable = ::_RTL_CONDITION_VARIABLE;
using Barrier            = ::_RTL_BARRIER;

// Inline storage with the SDK layout. Native getters expose the opaque SDK types.
struct Mutex_Storage {
    void *state = nullptr;
};

using Read_Write_Mutex_Storage = Mutex_Storage;

struct Condition_Variable_Storage {
    void *state = nullptr;
};

struct Barrier_Storage {
    Dword reserved1   = 0;
    Dword reserved2   = 0;
    uptr reserved3[2] = {};
    Dword reserved4   = 0;
    Dword reserved5   = 0;
};

// Same bit pattern as the Win32 invalid handle. That name is a macro, so this one differs.
inline const auto INVALID_HANDLE = reinterpret_cast<Handle>(~uptr{0});

// CreateDirectory fails past this unless the path has the \\?\ prefix.
inline constexpr usize LONG_PATH = 248;

struct File_Time {
    Dword low  = 0;
    Dword high = 0;
};

struct File_Attributes {
    Dword attributes = 0;
    File_Time created;
    File_Time accessed;
    File_Time written;
    Dword size_high  = 0;
    Dword size_low   = 0;
};

struct Large_Integer {
    long long value = 0;
};

// Same layout as WIN32_FIND_DATAW. FindExInfoBasic still writes this whole struct.
struct Find_Data {
    Dword attributes    = 0;
    File_Time created;
    File_Time accessed;
    File_Time written;
    Dword size_high     = 0;
    Dword size_low      = 0;
    Dword reserved0     = 0;
    Dword reserved1     = 0;
    wchar name[260]     = {};
    wchar alternate[14] = {};
};

struct Native_Path {
    wchar *data = nullptr;
    usize size  = 0;
};

// Copies `path` into temporary storage as UTF-16 with a trailing NUL.
// Paths of LONG_PATH or more UTF-16 units are expanded and prefixed with \\?\.
// `data` stays until rewind or destroy_temporary_storage. to_native_path() does not free it.
[[nodiscard]] NOSTD_API Native_Path to_native_path(String_View path) noexcept;

// Result lives in temporary storage until rewind or destroy_temporary_storage.
// utf16_to_utf8() does not free it. `size` excludes the trailing NUL.
[[nodiscard]] NOSTD_API String_View utf16_to_utf8(const wchar *data, usize size) noexcept;

[[nodiscard]] NOSTD_API Dword get_last_error() noexcept;

[[nodiscard]] NOSTD_API bool fill_secure_random(void *data, usize size) noexcept;

[[nodiscard]] inline File_Handle to_file_handle(uptr stored) noexcept {
    return reinterpret_cast<File_Handle>(stored);
}

[[nodiscard]] inline uptr to_stored_handle(File_Handle handle) noexcept {
    return reinterpret_cast<uptr>(handle);
}

} // namespace nostd::windows

#endif
