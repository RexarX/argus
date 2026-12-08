#include "filesystem.hpp"

#include <nostd/assert.hpp>
#include <nostd/mem/temporary_storage.hpp>
#include <nostd/panic.hpp>
#include <nostd/string.hpp>
#include <nostd/string_view.hpp>
#include <nostd/windows.hpp>

#include "../windows_api.hpp"

namespace nostd::windows {

namespace {

constexpr usize IO_CHUNK = 0x40000000u;

[[nodiscard]] File_Error to_file_error(Dword native_code) noexcept {
    switch (native_code) {
        case 0:   return File_Error::NONE;
        case 2:   // ERROR_FILE_NOT_FOUND
        case 3:   // ERROR_PATH_NOT_FOUND
        case 15:  // ERROR_INVALID_DRIVE
        case 53:  // ERROR_BAD_NETPATH
        case 67:  return File_Error::NOT_FOUND; // ERROR_BAD_NET_NAME
        case 5:   // ERROR_ACCESS_DENIED
        case 19:  return File_Error::ACCESS_DENIED; // ERROR_WRITE_PROTECT
        case 32:  // ERROR_SHARING_VIOLATION
        case 33:  // ERROR_LOCK_VIOLATION
        case 170: return File_Error::IN_USE; // ERROR_BUSY
        case 80:  // ERROR_FILE_EXISTS
        case 183: return File_Error::ALREADY_EXISTS;
        case 267: return File_Error::NOT_A_DIRECTORY; // ERROR_DIRECTORY
        case 145: return File_Error::DIRECTORY_NOT_EMPTY;
        case 4:   return File_Error::TOO_MANY_OPEN_FILES;
        case 8:   // ERROR_NOT_ENOUGH_MEMORY
        case 14:  // ERROR_OUTOFMEMORY
        case 39:  // ERROR_HANDLE_DISK_FULL
        case 112: return File_Error::NO_SPACE;
        case 123: // ERROR_INVALID_NAME
        case 161: // ERROR_BAD_PATHNAME
        case 206: return File_Error::INVALID_PATH; // ERROR_FILENAME_EXCED_RANGE
        default:  return File_Error::UNKNOWN;
    }
}

[[nodiscard]] File_Error last_error() noexcept {
    return to_file_error(get_last_error());
}

[[nodiscard]] constexpr File_Type type_from_attributes(Dword attributes) noexcept {
    if ((attributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0) return File_Type::SYMLINK;
    if ((attributes & FILE_ATTRIBUTE_DIRECTORY) != 0) return File_Type::DIRECTORY;
    return File_Type::FILE;
}

[[nodiscard]] constexpr usize wide_length(const wchar *text) noexcept {
    usize count = 0;
    while (text[count] != 0) {
        count += 1;
    }
    return count;
}

// The pattern lives in temporary storage and dies when read_directory or
// is_directory_target returns.
[[nodiscard]] wchar *find_pattern(const wchar *path, usize size) noexcept {
    const bool has_separator = size > 0 && (path[size - 1] == '\\' || path[size - 1] == '/');
    const usize extra        = has_separator ? 1 : 2;
    auto *pattern            = static_cast<wchar *>(allocate_temporary((size + extra + 1) * sizeof(wchar)));
    if (pattern == nullptr) [[unlikely]] {
        NOSTD_PANIC("Temporary allocation failed!");
    }
    for (usize index = 0; index < size; index += 1) {
        pattern[index] = path[index];
    }
    usize cursor = size;
    if (!has_separator) pattern[cursor++] = '\\';
    pattern[cursor++] = '*';
    pattern[cursor]   = 0;
    return pattern;
}

void use_slashes(String *path) noexcept {
    for (usize index = 0; index < path->size; index += 1) {
        if (path->data[index] == '\\') path->data[index] = '/';
    }
}

} // namespace

File_Error open_file(File *file, String_View path, File_Mode mode, bool sequential) noexcept {
    NOSTD_ASSERT(file != nullptr);
    NOSTD_ASSERT(file->handle == 0);
    if (is_empty(path)) return File_Error::INVALID_PATH;

    NOSTD_TEMPORARY_SCOPE();
    const Native_Path native = to_native_path(path);

    Dword access      = 0;
    Dword disposition = 0;
    switch (mode) {
        using enum File_Mode;
        case READ:
            access      = GENERIC_READ;
            disposition = OPEN_EXISTING;
            break;
        case WRITE:
            access      = GENERIC_WRITE;
            disposition = CREATE_ALWAYS;
            break;
        case CREATE_EXCLUSIVE:
            access      = GENERIC_WRITE;
            disposition = CREATE_NEW;
            break;
        case APPEND:
            access      = FILE_APPEND_DATA;
            disposition = OPEN_ALWAYS;
            break;
        case READ_WRITE:
            access      = GENERIC_READ | GENERIC_WRITE;
            disposition = OPEN_EXISTING;
            break;
    }

    Dword flags = FILE_ATTRIBUTE_NORMAL;
    if (sequential) flags |= FILE_FLAG_SEQUENTIAL_SCAN;
    if (mode == File_Mode::CREATE_EXCLUSIVE) flags |= FILE_FLAG_OPEN_REPARSE_POINT;
    const Dword share = FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE;
    Handle handle             = CreateFileW(native.data, access, share, nullptr, disposition, flags, nullptr);
    if (handle == INVALID_HANDLE) {
        const File_Error error = last_error();
        if (mode == File_Mode::CREATE_EXCLUSIVE && error == File_Error::ACCESS_DENIED) {
            File_Attributes attributes{};
            if (GetFileAttributesExW(native.data, 0, &attributes) != 0) return File_Error::ALREADY_EXISTS;
        }
        return error;
    }
    if (mode == File_Mode::CREATE_EXCLUSIVE && GetFileType(handle) != FILE_TYPE_DISK) {
        CloseHandle(handle);
        return File_Error::INVALID_PATH;
    }
    file->handle = to_stored_handle(handle);
    return File_Error::NONE;
}

void close_file(const File &file) noexcept {
    CloseHandle(to_file_handle(file.handle));
}

File_Error read_file(File *file, void *data, usize bytes, usize *bytes_read) noexcept {
    auto *pointer   = static_cast<u8 *>(data);
    usize remaining = bytes;
    while (remaining > 0) {
        const usize chunk = remaining > IO_CHUNK ? IO_CHUNK : remaining;
        Dword got = 0;
        const int ok = ReadFile(to_file_handle(file->handle), pointer, static_cast<Dword>(chunk), &got, nullptr);
        if (ok == 0) {
            const Dword code = GetLastError();
            if (code == ERROR_HANDLE_EOF) return File_Error::NONE;
            return to_file_error(code);
        }
        if (got == 0) return File_Error::NONE;
        pointer += got;
        remaining -= got;
        *bytes_read += got;
        if (got < chunk) return File_Error::NONE;
    }
    return File_Error::NONE;
}

File_Error write_file(File *file, const void *data, usize bytes) noexcept {
    const auto *pointer = static_cast<const u8 *>(data);
    usize remaining     = bytes;
    while (remaining > 0) {
        const usize chunk    = remaining > IO_CHUNK ? IO_CHUNK : remaining;
        Dword written = 0;
        const int ok = WriteFile(
                to_file_handle(file->handle),
                pointer,
                static_cast<Dword>(chunk),
                &written,
                nullptr);
        if (ok == 0 || written == 0) {
            if (ok == 0) return last_error();
            return File_Error::NO_SPACE;
        }
        pointer += written;
        remaining -= written;
    }
    return File_Error::NONE;
}

File_Error seek_file(File *file, s64 offset, Seek_Origin origin) noexcept {
    Dword method = FILE_BEGIN;
    switch (origin) {
        using enum Seek_Origin;
        case START:   method = FILE_BEGIN; break;
        case CURRENT: method = FILE_CURRENT; break;
        case END:     method = FILE_END; break;
    }
    Large_Integer distance{};
    distance.value = offset;
    if (SetFilePointerEx(to_file_handle(file->handle), distance, nullptr, method) == 0) return last_error();
    return File_Error::NONE;
}

File_Error sync_file(File *file) noexcept {
    if (FlushFileBuffers(to_file_handle(file->handle)) == 0) return last_error();
    return File_Error::NONE;
}

File_Error get_file_position(const File &file, u64 *position) noexcept {
    Large_Integer distance{};
    Large_Integer result{};
    if (SetFilePointerEx(to_file_handle(file.handle), distance, &result, FILE_CURRENT) == 0) return last_error();
    if (result.value < 0) return File_Error::UNKNOWN;
    *position = static_cast<u64>(result.value);
    return File_Error::NONE;
}

File_Error get_file_size(const File &file, u64 *size) noexcept {
    Large_Integer result{};
    if (GetFileSizeEx(to_file_handle(file.handle), &result) == 0) return last_error();
    if (result.value < 0) return File_Error::UNKNOWN;
    *size = static_cast<u64>(result.value);
    return File_Error::NONE;
}

File_Error get_path_info(String_View path, File_Info *info) noexcept {
    NOSTD_TEMPORARY_SCOPE();
    const Native_Path native = to_native_path(path);

    File_Attributes attributes{};
    if (GetFileAttributesExW(native.data, 0, &attributes) == 0) return last_error();
    const u64 written = (static_cast<u64>(attributes.written.high) << 32) | static_cast<u64>(attributes.written.low);
    info->size              = (static_cast<u64>(attributes.size_high) << 32) | static_cast<u64>(attributes.size_low);
    info->modification_time = system_time_from_file_time(written);
    info->type              = type_from_attributes(attributes.attributes);
    return File_Error::NONE;
}

File_Error delete_file(String_View path) noexcept {
    NOSTD_TEMPORARY_SCOPE();
    const Native_Path native = to_native_path(path);
    if (DeleteFileW(native.data) != 0) return File_Error::NONE;
    const File_Error error = last_error();
    if (error != File_Error::ACCESS_DENIED) return error;

    File_Attributes attributes{};
    if (GetFileAttributesExW(native.data, 0, &attributes) == 0) return error;
    if ((attributes.attributes & FILE_ATTRIBUTE_READONLY) == 0) return error;
    const Dword cleared = attributes.attributes & ~FILE_ATTRIBUTE_READONLY;
    if (SetFileAttributesW(native.data, cleared) == 0) return error;
    if (DeleteFileW(native.data) == 0) return last_error();
    return File_Error::NONE;
}

File_Error delete_link(String_View path) noexcept {
    const File_Error error = windows::delete_file(path);
    if (error == File_Error::NONE) return File_Error::NONE;
    return windows::delete_directory(path);
}

File_Error move_path(String_View from, String_View to) noexcept {
    NOSTD_TEMPORARY_SCOPE();
    const Native_Path source      = to_native_path(from);
    const Native_Path destination = to_native_path(to);
    const Dword flags     = MOVEFILE_REPLACE_EXISTING | MOVEFILE_COPY_ALLOWED;
    if (MoveFileExW(source.data, destination.data, flags) == 0) return last_error();
    return File_Error::NONE;
}

File_Error copy_file(String_View from, String_View to) noexcept {
    NOSTD_TEMPORARY_SCOPE();
    const Native_Path source      = to_native_path(from);
    const Native_Path destination = to_native_path(to);
    if (CopyFileW(source.data, destination.data, 0) == 0) return last_error();
    return File_Error::NONE;
}

File_Error map_file(Mapped_File *mapped, String_View path) noexcept {
    NOSTD_TEMPORARY_SCOPE();
    const Native_Path native = to_native_path(path);

    const Dword share = FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE;
    Handle file               = CreateFileW(
            native.data,
            GENERIC_READ,
            share,
            nullptr,
            OPEN_EXISTING,
            FILE_ATTRIBUTE_NORMAL,
            nullptr);
    if (file == INVALID_HANDLE) return last_error();

    Large_Integer size{};
    if (GetFileSizeEx(file, &size) == 0) {
        const File_Error error = last_error();
        CloseHandle(file);
        return error;
    }
    if (size.value <= 0) {
        CloseHandle(file);
        return File_Error::NONE;
    }
    if (static_cast<u64>(size.value) > USIZE_MAX) {
        CloseHandle(file);
        return File_Error::UNKNOWN;
    }

    Handle mapping = CreateFileMappingW(file, nullptr, PAGE_READONLY, 0, 0, nullptr);
    if (mapping == nullptr || mapping == INVALID_HANDLE) {
        const File_Error error = last_error();
        CloseHandle(file);
        return error;
    }

    void *view             = MapViewOfFile(mapping, FILE_MAP_READ, 0, 0, 0);
    const File_Error error = view == nullptr ? last_error() : File_Error::NONE;
    CloseHandle(mapping);
    CloseHandle(file);
    if (error != File_Error::NONE) return error;

    mapped->data = static_cast<const char *>(view);
    mapped->size = static_cast<usize>(size.value);
    return File_Error::NONE;
}

void unmap_file(const Mapped_File &mapped) noexcept {
    UnmapViewOfFile(mapped.data);
}

File_Error make_directory(String_View path) noexcept {
    NOSTD_TEMPORARY_SCOPE();
    const Native_Path native = to_native_path(path);
    if (CreateDirectoryW(native.data, nullptr) != 0) return File_Error::NONE;
    return last_error();
}

File_Error delete_directory(String_View path) noexcept {
    NOSTD_TEMPORARY_SCOPE();
    const Native_Path native = to_native_path(path);
    if (RemoveDirectoryW(native.data) == 0) return last_error();
    return File_Error::NONE;
}

File_Error read_directory(String_View path, Directory_Callback callback, void *user) noexcept {
    NOSTD_ASSERT(callback != nullptr);
    NOSTD_TEMPORARY_SCOPE();
    const Native_Path native = to_native_path(path);

    wchar *pattern = find_pattern(native.data, native.size);
    Find_Data data{};
    Handle find = FindFirstFileExW(
            pattern,
            FIND_INFO_BASIC,
            &data,
            FIND_SEARCH_NAME_MATCH,
            nullptr,
            FIND_FIRST_EX_LARGE_FETCH);
    if (find == INVALID_HANDLE) return last_error();

    File_Error error = File_Error::NONE;
    while (true) {
        const usize length     = wide_length(data.name);
        const String_View utf8 = utf16_to_utf8(data.name, length);
        callback(utf8, type_from_attributes(data.attributes), user);

        if (FindNextFileW(find, &data) == 0) {
            if (GetLastError() != ERROR_NO_MORE_FILES) error = last_error();
            break;
        }
    }

    FindClose(find);
    return error;
}

bool is_directory_target(String_View path) noexcept {
    NOSTD_TEMPORARY_SCOPE();
    const Native_Path native = to_native_path(path);
    wchar *pattern           = find_pattern(native.data, native.size);
    Find_Data data{};
    Handle find = FindFirstFileExW(
            pattern,
            FIND_INFO_BASIC,
            &data,
            FIND_SEARCH_NAME_MATCH,
            nullptr,
            FIND_FIRST_EX_LARGE_FETCH);
    if (find == INVALID_HANDLE) return false;
    FindClose(find);
    return true;
}

File_Error get_absolute_path(String_View path, String *out, Allocator allocator) noexcept {
    NOSTD_TEMPORARY_SCOPE();
    const Native_Path native    = to_native_path(path);
    const Dword needed  = GetFullPathNameW(native.data, 0, nullptr, nullptr);
    if (needed == 0) return last_error();

    auto *full = static_cast<wchar *>(allocate_temporary(static_cast<usize>(needed) * sizeof(wchar)));
    if (full == nullptr) [[unlikely]] {
        NOSTD_PANIC("Temporary allocation failed!");
    }
    const Dword written = GetFullPathNameW(native.data, needed, full, nullptr);
    if (written == 0 || written >= needed) return last_error();

    const String_View text = utf16_to_utf8(full, written);
    init(out, allocator);
    append(out, text);
    use_slashes(out);
    return File_Error::NONE;
}

File_Error get_working_directory(String *out, Allocator allocator) noexcept {
    const Dword needed = GetCurrentDirectoryW(0, nullptr);
    if (needed == 0) return last_error();

    NOSTD_TEMPORARY_SCOPE();
    auto *wide = static_cast<wchar *>(allocate_temporary(static_cast<usize>(needed) * sizeof(wchar)));
    if (wide == nullptr) [[unlikely]] {
        NOSTD_PANIC("Temporary allocation failed!");
    }
    const Dword written = GetCurrentDirectoryW(needed, wide);
    if (written == 0 || written >= needed) return last_error();

    const String_View text = utf16_to_utf8(wide, written);
    init(out, allocator);
    append(out, text);
    use_slashes(out);
    return File_Error::NONE;
}

File_Error set_working_directory(String_View path) noexcept {
    NOSTD_TEMPORARY_SCOPE();
    const Native_Path native = to_native_path(path);
    if (SetCurrentDirectoryW(native.data) == 0) return last_error();
    return File_Error::NONE;
}

} // namespace nostd::windows
