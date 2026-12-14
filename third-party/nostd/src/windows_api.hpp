#pragma once

// kernel32 declarations for the Windows backends. Not installed.
// The Win32 constant names are macros in windows.h, so this header stays private.

#include <nostd/windows.hpp>

#if NOSTD_OS_WINDOWS

#if defined(_M_IX86) || defined(__i386__)
#define NOSTD_WINAPI __stdcall
#else
#define NOSTD_WINAPI
#endif

namespace nostd::windows {

inline constexpr Dword WAIT_SIGNALED  = 0;
inline constexpr Dword WAIT_TIMED_OUT = 258;
inline constexpr Dword WAIT_FOREVER   = 0xFFFFFFFFu;

inline constexpr Dword GENERIC_READ                 = 0x80000000u;
inline constexpr Dword GENERIC_WRITE                = 0x40000000u;
inline constexpr Dword FILE_APPEND_DATA             = 4;
inline constexpr Dword CREATE_NEW                   = 1;
inline constexpr Dword FILE_SHARE_READ              = 0x00000001u;
inline constexpr Dword FILE_SHARE_WRITE             = 0x00000002u;
inline constexpr Dword FILE_SHARE_DELETE            = 0x00000004u;
inline constexpr Dword CREATE_ALWAYS                = 2;
inline constexpr Dword OPEN_EXISTING                = 3;
inline constexpr Dword OPEN_ALWAYS                  = 4;
inline constexpr Dword FILE_ATTRIBUTE_READONLY      = 0x00000001u;
inline constexpr Dword FILE_ATTRIBUTE_DIRECTORY     = 0x00000010u;
inline constexpr Dword FILE_ATTRIBUTE_NORMAL        = 0x00000080u;
inline constexpr Dword FILE_ATTRIBUTE_REPARSE_POINT = 0x00000400u;
inline constexpr Dword FILE_FLAG_BACKUP_SEMANTICS   = 0x02000000u;
inline constexpr Dword FILE_FLAG_OPEN_REPARSE_POINT = 0x00200000u;
inline constexpr Dword FILE_FLAG_SEQUENTIAL_SCAN    = 0x08000000u;
inline constexpr Dword FILE_BEGIN                   = 0;
inline constexpr Dword FILE_CURRENT                 = 1;
inline constexpr Dword FILE_END                     = 2;
inline constexpr Dword FILE_TYPE_UNKNOWN            = 0;
inline constexpr Dword FILE_TYPE_DISK               = 1;
inline constexpr Dword MOVEFILE_REPLACE_EXISTING    = 0x00000001u;
inline constexpr Dword MOVEFILE_COPY_ALLOWED        = 0x00000002u;
inline constexpr Dword INVALID_FILE_ATTRIBUTES      = 0xFFFFFFFFu;
inline constexpr Dword PAGE_READONLY                = 0x02u;
inline constexpr Dword FILE_MAP_READ                = 0x00000004u;
inline constexpr Dword FIND_INFO_BASIC              = 1;
inline constexpr Dword FIND_SEARCH_NAME_MATCH       = 0;
inline constexpr Dword FIND_FIRST_EX_LARGE_FETCH    = 2;
inline constexpr Dword ERROR_NO_MORE_FILES          = 18;
inline constexpr Dword ERROR_HANDLE_EOF             = 38;
inline constexpr Dword MEM_COMMIT                   = 0x00001000u;
inline constexpr Dword MEM_RESERVE                  = 0x00002000u;
inline constexpr Dword MEM_DECOMMIT                 = 0x00004000u;
inline constexpr Dword MEM_RELEASE                  = 0x00008000u;
inline constexpr Dword PAGE_NOACCESS                = 0x01u;
inline constexpr Dword PAGE_READWRITE               = 0x04u;

// Same prefix as SYSTEM_INFO. Only the fields this library reads are named.
struct System_Info {
    u16 architecture             = 0;
    u16 reserved                 = 0;
    Dword page_size              = 0;
    void *minimum_address        = nullptr;
    void *maximum_address        = nullptr;
    uptr active_processor_mask   = 0;
    Dword processor_count        = 0;
    Dword processor_type         = 0;
    Dword allocation_granularity = 0;
    u16 processor_level          = 0;
    u16 processor_revision       = 0;
};

inline constexpr auto STD_INPUT_HANDLE  = static_cast<Dword>(-10);
inline constexpr auto STD_OUTPUT_HANDLE = static_cast<Dword>(-11);
inline constexpr auto STD_ERROR_HANDLE  = static_cast<Dword>(-12);

// Same layout as SYSTEMTIME.
struct System_Fields {
    u16 year         = 0;
    u16 month        = 0;
    u16 day_of_week  = 0;
    u16 day          = 0;
    u16 hour         = 0;
    u16 minute       = 0;
    u16 second       = 0;
    u16 milliseconds = 0;
};

} // namespace nostd::windows

extern "C" {

__declspec(dllimport) void * NOSTD_WINAPI GetProcessHeap(void);
__declspec(dllimport) void * NOSTD_WINAPI HeapAlloc(void *heap, nostd::windows::Dword flags, nostd::usize size);
__declspec(dllimport) int NOSTD_WINAPI HeapFree(void *heap, nostd::windows::Dword flags, void *memory);

__declspec(dllimport) int NOSTD_WINAPI CopyFileW(const wchar_t *from, const wchar_t *to, int fail_if_exists);
__declspec(dllimport) int NOSTD_WINAPI CreateDirectoryW(const wchar_t *path, void *security);
__declspec(dllimport) int NOSTD_WINAPI RemoveDirectoryW(const wchar_t *path);
__declspec(dllimport) void * NOSTD_WINAPI CreateFileMappingW(
        void *file,
        void *security,
        nostd::windows::Dword protect,
        nostd::windows::Dword size_high,
        nostd::windows::Dword size_low,
        const wchar_t *name);
__declspec(dllimport) void * NOSTD_WINAPI CreateFileW(
        const wchar_t *path,
        nostd::windows::Dword access,
        nostd::windows::Dword share,
        void *security,
        nostd::windows::Dword disposition,
        nostd::windows::Dword flags,
        void *template_file);
__declspec(dllimport) int NOSTD_WINAPI DeleteFileW(const wchar_t *path);
__declspec(dllimport) int NOSTD_WINAPI FindClose(void *find);
__declspec(dllimport) void * NOSTD_WINAPI FindFirstFileExW(
        const wchar_t *pattern,
        nostd::windows::Dword info_level,
        void *data,
        nostd::windows::Dword search,
        void *filter,
        nostd::windows::Dword flags);
__declspec(dllimport) int NOSTD_WINAPI FindNextFileW(void *find, void *data);
__declspec(dllimport) int NOSTD_WINAPI FlushFileBuffers(void *file);
__declspec(dllimport) nostd::windows::Dword NOSTD_WINAPI GetCurrentDirectoryW(nostd::windows::Dword capacity, wchar_t *buffer);
__declspec(dllimport) int NOSTD_WINAPI GetFileAttributesExW(const wchar_t *path, nostd::windows::Dword level, void *info);
__declspec(dllimport) int NOSTD_WINAPI GetFileSizeEx(void *file, nostd::windows::Large_Integer *size);
__declspec(dllimport) nostd::windows::Dword NOSTD_WINAPI GetFileType(void *file);
__declspec(dllimport) nostd::windows::Dword NOSTD_WINAPI GetFullPathNameW(
        const wchar_t *path,
        nostd::windows::Dword capacity,
        wchar_t *buffer,
        wchar_t **name);
__declspec(dllimport) void * NOSTD_WINAPI MapViewOfFile(
        void *mapping,
        nostd::windows::Dword access,
        nostd::windows::Dword offset_high,
        nostd::windows::Dword offset_low,
        nostd::usize bytes);
__declspec(dllimport) int NOSTD_WINAPI UnmapViewOfFile(const void *view);
__declspec(dllimport) int NOSTD_WINAPI MoveFileExW(const wchar_t *from, const wchar_t *to, nostd::windows::Dword flags);
__declspec(dllimport) int NOSTD_WINAPI ReadFile(
        void *file,
        void *buffer,
        nostd::windows::Dword bytes,
        nostd::windows::Dword *read,
        void *overlapped);
__declspec(dllimport) int NOSTD_WINAPI WriteFile(
        void *file,
        const void *buffer,
        nostd::windows::Dword bytes,
        nostd::windows::Dword *written,
        void *overlapped);
__declspec(dllimport) int NOSTD_WINAPI SetCurrentDirectoryW(const wchar_t *path);
__declspec(dllimport) int NOSTD_WINAPI SetFileAttributesW(const wchar_t *path, nostd::windows::Dword attributes);
__declspec(dllimport) int NOSTD_WINAPI SetFilePointerEx(
        void *file,
        nostd::windows::Large_Integer distance,
        nostd::windows::Large_Integer *result,
        nostd::windows::Dword method);

__declspec(dllimport) nostd::windows::Dword NOSTD_WINAPI GetLastError(void);

__declspec(dllimport) void * NOSTD_WINAPI GetStdHandle(nostd::windows::Dword which);
__declspec(dllimport) int NOSTD_WINAPI CloseHandle(void *handle);

__declspec(dllimport) int NOSTD_WINAPI GetConsoleMode(void *handle, nostd::windows::Dword *mode);
__declspec(dllimport) int NOSTD_WINAPI WriteConsoleW(
        void *handle,
        const void *text,
        nostd::windows::Dword chars,
        nostd::windows::Dword *written,
        void *reserved);

__declspec(dllimport) void NOSTD_WINAPI GetSystemInfo(nostd::windows::System_Info *info);

__declspec(dllimport) int NOSTD_WINAPI QueryPerformanceCounter(nostd::windows::Large_Integer *count);
__declspec(dllimport) int NOSTD_WINAPI QueryPerformanceFrequency(nostd::windows::Large_Integer *frequency);

__declspec(dllimport) void NOSTD_WINAPI GetSystemTimePreciseAsFileTime(nostd::windows::File_Time *time);
__declspec(dllimport) int NOSTD_WINAPI FileTimeToSystemTime(
        const nostd::windows::File_Time *file,
        nostd::windows::System_Fields *fields);
__declspec(dllimport) int NOSTD_WINAPI SystemTimeToFileTime(
        const nostd::windows::System_Fields *fields,
        nostd::windows::File_Time *file);
__declspec(dllimport) int NOSTD_WINAPI SystemTimeToTzSpecificLocalTime(
        const void *zone,
        const nostd::windows::System_Fields *utc,
        nostd::windows::System_Fields *local);
__declspec(dllimport) int NOSTD_WINAPI TzSpecificLocalTimeToSystemTime(
        const void *zone,
        const nostd::windows::System_Fields *local,
        nostd::windows::System_Fields *utc);

__declspec(dllimport) void * NOSTD_WINAPI CreateWaitableTimerExW(
        void *attributes,
        const wchar_t *name,
        nostd::windows::Dword flags,
        nostd::windows::Dword access);
__declspec(dllimport) int NOSTD_WINAPI SetWaitableTimer(
        void *timer,
        const nostd::windows::Large_Integer *due,
        long period,
        void *routine,
        void *argument,
        int resume);
__declspec(dllimport) nostd::windows::Dword NOSTD_WINAPI WaitForSingleObject(void *handle, nostd::windows::Dword milliseconds);
__declspec(dllimport) void NOSTD_WINAPI Sleep(nostd::windows::Dword milliseconds);
__declspec(dllimport) int NOSTD_WINAPI SwitchToThread(void);
__declspec(dllimport) nostd::windows::Dword NOSTD_WINAPI GetCurrentThreadId(void);
__declspec(dllimport) nostd::windows::Dword NOSTD_WINAPI GetActiveProcessorCount(nostd::u16 group);
__declspec(dllimport) nostd::windows::Dword NOSTD_WINAPI GetThreadId(void *thread);

__declspec(dllimport) void NOSTD_WINAPI InitializeSRWLock(nostd::windows::Mutex *mutex);
__declspec(dllimport) void NOSTD_WINAPI AcquireSRWLockExclusive(nostd::windows::Mutex *mutex);
__declspec(dllimport) void NOSTD_WINAPI AcquireSRWLockShared(nostd::windows::Mutex *mutex);
__declspec(dllimport) unsigned char NOSTD_WINAPI TryAcquireSRWLockExclusive(nostd::windows::Mutex *mutex);
__declspec(dllimport) unsigned char NOSTD_WINAPI TryAcquireSRWLockShared(nostd::windows::Mutex *mutex);
__declspec(dllimport) void NOSTD_WINAPI ReleaseSRWLockExclusive(nostd::windows::Mutex *mutex);
__declspec(dllimport) void NOSTD_WINAPI ReleaseSRWLockShared(nostd::windows::Mutex *mutex);

__declspec(dllimport) void NOSTD_WINAPI InitializeConditionVariable(nostd::windows::Condition_Variable *condition);
__declspec(dllimport) int NOSTD_WINAPI SleepConditionVariableSRW(
        nostd::windows::Condition_Variable *condition,
        nostd::windows::Mutex *mutex,
        nostd::windows::Dword milliseconds,
        nostd::windows::Dword flags);
__declspec(dllimport) void NOSTD_WINAPI WakeConditionVariable(nostd::windows::Condition_Variable *condition);
__declspec(dllimport) void NOSTD_WINAPI WakeAllConditionVariable(nostd::windows::Condition_Variable *condition);

__declspec(dllimport) void * NOSTD_WINAPI CreateSemaphoreW(
        void *attributes,
        long initial_count,
        long maximum_count,
        const wchar_t *name);
__declspec(dllimport) int NOSTD_WINAPI ReleaseSemaphore(void *semaphore, long count, long *previous_count);

__declspec(dllimport) int NOSTD_WINAPI InitializeSynchronizationBarrier(
        nostd::windows::Barrier *barrier,
        long participant_count,
        long spin_count);
__declspec(dllimport) int NOSTD_WINAPI EnterSynchronizationBarrier(
        nostd::windows::Barrier *barrier,
        nostd::windows::Dword flags);
__declspec(dllimport) int NOSTD_WINAPI DeleteSynchronizationBarrier(nostd::windows::Barrier *barrier);

__declspec(dllimport) void * NOSTD_WINAPI VirtualAlloc(
        void *address,
        nostd::usize size,
        nostd::windows::Dword type,
        nostd::windows::Dword protect);
__declspec(dllimport) int NOSTD_WINAPI VirtualFree(
        void *address,
        nostd::usize size,
        nostd::windows::Dword type);

}

#undef NOSTD_WINAPI

#ifdef _MSC_VER
#pragma comment(lib, "kernel32.lib")
#endif

#endif
