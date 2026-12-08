#pragma once

#include <nostd/array.hpp>
#include <nostd/assert.hpp>
#include <nostd/format.hpp>
#include <nostd/mem/allocator.hpp>
#include <nostd/meta.hpp>
#include <nostd/native.hpp>
#include <nostd/platform.hpp>
#include <nostd/slice.hpp>
#include <nostd/string.hpp>
#include <nostd/string_view.hpp>
#include <nostd/time.hpp>
#include <nostd/types.hpp>

namespace nostd {

enum class File_Error : u8 {
    NONE,
    NOT_FOUND,
    ACCESS_DENIED,
    ALREADY_EXISTS,
    NOT_A_DIRECTORY,
    IS_A_DIRECTORY,
    DIRECTORY_NOT_EMPTY,
    IN_USE,
    NO_SPACE,
    TOO_MANY_OPEN_FILES,
    INVALID_PATH,
    UNKNOWN,
};

enum class File_Mode : u8 {
    READ,
    WRITE,
    APPEND,
    READ_WRITE,
    CREATE_EXCLUSIVE,
};

enum class Seek_Origin : u8 {
    START,
    CURRENT,
    END,
};

enum class File_Type : u8 {
    NONE,
    FILE,
    DIRECTORY,
    SYMLINK,
    OTHER,
};

enum class Visit_Result : u8 {
    CONTINUE,
    SKIP,
    STOP,
};

// 0 is closed. A POSIX descriptor is stored plus one, because descriptor 0 is valid.
struct File {
    uptr handle = 0;
};

// modification_time counts nanoseconds since the Unix epoch.
struct File_Info {
    u64 size       = 0;
    System_Time modification_time;
    File_Type type = File_Type::NONE;
};

struct Mapped_File {
    const char *data = nullptr;
    usize size       = 0;
};

// First automatic file buffer. Callers can pass their own storage instead.
inline constexpr usize FILE_BUFFER_CAPACITY = 64 * 1024;

struct Buffered_Writer {
    File *file       = nullptr;
    u8 *data         = nullptr;
    usize size       = 0;
    usize capacity   = 0;
    Allocator allocator;
    File_Error error = File_Error::NONE;
};

struct Buffered_Reader {
    File *file       = nullptr;
    u8 *data         = nullptr;
    usize start      = 0;
    usize end        = 0;
    usize capacity   = 0;
    Allocator allocator;
    File_Error error = File_Error::NONE;
};

// `name` and `path` view the walk's path buffer and die when the callback returns.
struct Directory_Entry {
    String_View name;
    String_View path;
    File_Type type = File_Type::NONE;
};

struct Visit_Options {
    bool recursive       = false;
    bool follow_symlinks = false;
};

using Directory_Visitor = Visit_Result (*)(const Directory_Entry &entry, void *user) noexcept;

template <typename T>
concept Is_Visit_Result = Is_Same<Remove_CVRef_Type<T>, Visit_Result>;

template <typename Visitor>
concept Is_Directory_Visitor = requires(Visitor &visitor, const Directory_Entry &entry) {
    { visitor(entry) } -> Is_Visit_Result;
};

[[nodiscard]] constexpr String_View to_string_view(File_Error error) noexcept {
    switch (error) {
        using enum File_Error;
        case NONE:                return "none";
        case NOT_FOUND:           return "not found";
        case ACCESS_DENIED:       return "access denied";
        case ALREADY_EXISTS:      return "already exists";
        case NOT_A_DIRECTORY:     return "not a directory";
        case IS_A_DIRECTORY:      return "is a directory";
        case DIRECTORY_NOT_EMPTY: return "directory not empty";
        case IN_USE:              return "in use";
        case NO_SPACE:            return "no space";
        case TOO_MANY_OPEN_FILES: return "too many open files";
        case INVALID_PATH:        return "invalid path";
        case UNKNOWN:             return "unknown";
    }
    return "unknown";
}

// --- File handle ---

NOSTD_API File_Error open(File *file, String_View path, File_Mode mode) noexcept;
NOSTD_API void close(File *file) noexcept;

// A short read is end of file, not an error. `bytes_read` is always written.
[[nodiscard]] NOSTD_API File_Error read(File *file, void *data, usize bytes, usize *bytes_read) noexcept;

// Writes every byte or returns an error.
[[nodiscard]] NOSTD_API File_Error write(File *file, const void *data, usize bytes) noexcept;
[[nodiscard]] inline File_Error write(File *file, String_View text) noexcept {
    NOSTD_ASSERT(text.data != nullptr || text.size == 0);
    return write(file, text.data, text.size);
}

[[nodiscard]] NOSTD_API File_Error seek(File *file, s64 offset, Seek_Origin origin) noexcept;
[[nodiscard]] NOSTD_API File_Error sync_to_disk(File *file) noexcept;

[[nodiscard]] constexpr bool is_open(const File &file) noexcept {
    return file.handle != 0;
}

[[nodiscard]] inline native::File_Handle get_native_handle(const File &file) noexcept {
    NOSTD_ASSERT(is_open(file));
    return native::to_file_handle(file.handle);
}

// The caller gives away `handle`. close releases it.
[[nodiscard]] inline File create_file_from_native(native::File_Handle handle) noexcept {
    File file{};
    file.handle = native::to_stored_handle(handle);
    return file;
}

[[nodiscard]] NOSTD_API File_Error get_position(const File &file, u64 *position) noexcept;
[[nodiscard]] NOSTD_API File_Error get_size(const File &file, u64 *size) noexcept;

// --- Whole file ---

// `out` must be uninitialized. It is left empty when the read fails.
[[nodiscard]] NOSTD_API File_Error read_entire_file(
        String_View path,
        String *out,
        Allocator allocator = get_allocator()) noexcept;

[[nodiscard]] NOSTD_API File_Error read_entire_file(
        File *file,
        String *out,
        Allocator allocator = get_allocator()) noexcept;

[[nodiscard]] NOSTD_API File_Error write_entire_file(String_View path, const void *data, usize bytes) noexcept;

[[nodiscard]] inline File_Error write_entire_file(String_View path, String_View text) noexcept {
    NOSTD_ASSERT(text.data != nullptr || text.size == 0);
    return write_entire_file(path, text.data, text.size);
}

[[nodiscard]] NOSTD_API File_Error append_to_file(String_View path, const void *data, usize bytes) noexcept;

[[nodiscard]] inline File_Error append_to_file(String_View path, String_View text) noexcept {
    NOSTD_ASSERT(text.data != nullptr || text.size == 0);
    return append_to_file(path, text.data, text.size);
}

// --- File operations ---

[[nodiscard]] NOSTD_API File_Error get_file_info(String_View path, File_Info *info) noexcept;
[[nodiscard]] NOSTD_API File_Error delete_file(String_View path) noexcept;

// Replaces an existing destination file.
[[nodiscard]] NOSTD_API File_Error move_path(String_View from, String_View to) noexcept;
[[nodiscard]] NOSTD_API File_Error copy_file(String_View from, String_View to) noexcept;

[[nodiscard]] NOSTD_API bool path_exists(String_View path) noexcept;
[[nodiscard]] NOSTD_API bool is_file(String_View path) noexcept;
[[nodiscard]] NOSTD_API bool is_directory(String_View path) noexcept;

// --- Mapping ---

// An empty file succeeds with a null pointer and size 0.
[[nodiscard]] NOSTD_API File_Error map_file(Mapped_File *mapped, String_View path) noexcept;
NOSTD_API void unmap_file(Mapped_File *mapped) noexcept;

[[nodiscard]] constexpr String_View to_string_view(const Mapped_File &mapped) noexcept {
    if (mapped.data == nullptr || mapped.size == 0) return {};
    return create_string_view(mapped.data, mapped.size);
}

// --- Buffered I/O ---

namespace detail {

[[nodiscard]] inline File_Error keep_error(File_Error *stored, File_Error error) noexcept {
    NOSTD_ASSERT(stored != nullptr);
    if (*stored == File_Error::NONE) *stored = error;
    return *stored;
}

} // namespace detail

NOSTD_API void init(
        Buffered_Writer *writer,
        File *file,
        usize capacity = FILE_BUFFER_CAPACITY,
        Allocator allocator = get_allocator()) noexcept;

inline void init_with_allocator(
        Buffered_Writer *writer,
        File *file,
        Allocator allocator = get_allocator()) noexcept {
    init(writer, file, FILE_BUFFER_CAPACITY, allocator);
}

inline void init_with_capacity(Buffered_Writer *writer, File *file, usize capacity) noexcept {
    init(writer, file, capacity);
}

NOSTD_API void init(Buffered_Writer *writer, File *file, Slice<u8> buffer) noexcept;

// The caller flushes first. A leftover buffer is a caller mistake.
inline void destroy(Buffered_Writer *writer) noexcept {
    NOSTD_ASSERT(writer != nullptr);
    NOSTD_ASSERT(writer->size == 0);

    if (is_valid(writer->allocator)) free(writer->allocator, writer->data);
    *writer = {};
}

[[nodiscard]] NOSTD_API File_Error flush(Buffered_Writer *writer) noexcept;

[[nodiscard]] NOSTD_API File_Error write(Buffered_Writer *writer, const void *data, usize bytes) noexcept;

[[nodiscard]] inline File_Error write(Buffered_Writer *writer, String_View text) noexcept {
    NOSTD_ASSERT(text.data != nullptr || text.size == 0);
    return write(writer, text.data, text.size);
}

namespace detail {

[[nodiscard]] NOSTD_API bool writer_overflow(void *user, Format_Buffer *buffer, usize needed) noexcept;

template <typename Format, typename... Args>
[[nodiscard]] inline File_Error print_buffered(
        Buffered_Writer *writer,
        const Format &fmt,
        const Args &...args) noexcept {
    NOSTD_ASSERT(writer != nullptr);
    NOSTD_ASSERT(writer->data != nullptr);
    if (writer->error != File_Error::NONE) return writer->error;

    Format_Buffer buffer{};
    const usize tail = writer->capacity - writer->size;
    init(&buffer, reinterpret_cast<char *>(writer->data + writer->size), tail);
    buffer.overflow = writer_overflow;
    buffer.user     = writer;

    const Format_Error error = format_to(&buffer, fmt, args...);
    writer->size += buffer.size;
    if (writer->error != File_Error::NONE) return writer->error;
    if (error != Format_Error::NONE) return keep_error(&writer->error, File_Error::UNKNOWN);
    return File_Error::NONE;
}

} // namespace detail

template <typename... Args>
[[nodiscard]] inline File_Error print(
        Buffered_Writer *writer,
        Identity<Format_String<Args...>> fmt,
        const Args &...args) noexcept {
    return detail::print_buffered(writer, fmt, args...);
}

template <typename... Args>
[[nodiscard]] inline File_Error print(
        Buffered_Writer *writer,
        const Runtime_Format_String &fmt,
        const Args &...args) noexcept {
    return detail::print_buffered(writer, fmt, args...);
}

template <typename... Args>
[[nodiscard]] inline File_Error println(
        Buffered_Writer *writer,
        Identity<Format_String<Args...>> fmt,
        const Args &...args) noexcept {
    const File_Error error = print(writer, fmt, args...);
    if (error != File_Error::NONE) return error;
    return write(writer, "\n", 1);
}

template <typename... Args>
[[nodiscard]] inline File_Error println(
        Buffered_Writer *writer,
        const Runtime_Format_String &fmt,
        const Args &...args) noexcept {
    const File_Error error = print(writer, fmt, args...);
    if (error != File_Error::NONE) return error;
    return write(writer, "\n", 1);
}

NOSTD_API void init(
        Buffered_Reader *reader,
        File *file,
        usize capacity = FILE_BUFFER_CAPACITY,
        Allocator allocator = get_allocator()) noexcept;

inline void init_with_allocator(
        Buffered_Reader *reader,
        File *file,
        Allocator allocator = get_allocator()) noexcept {
    init(reader, file, FILE_BUFFER_CAPACITY, allocator);
}

inline void init_with_capacity(Buffered_Reader *reader, File *file, usize capacity) noexcept {
    init(reader, file, capacity);
}

NOSTD_API void init(Buffered_Reader *reader, File *file, Slice<u8> buffer) noexcept;

inline void destroy(Buffered_Reader *reader) noexcept {
    NOSTD_ASSERT(reader != nullptr);
    if (is_valid(reader->allocator)) free(reader->allocator, reader->data);
    *reader = {};
}

[[nodiscard]] NOSTD_API File_Error read(
        Buffered_Reader *reader,
        void *data,
        usize bytes,
        usize *bytes_read) noexcept;

// Clears `line`, then appends the next line without its newline. A final line
// with no newline is still returned. False means end of file or a sticky error.
[[nodiscard]] NOSTD_API bool read_line(Buffered_Reader *reader, String *line) noexcept;

// --- Directories ---

// An existing directory is success. An existing file is ALREADY_EXISTS.
[[nodiscard]] NOSTD_API File_Error make_directory(String_View path) noexcept;
[[nodiscard]] NOSTD_API File_Error make_directory_recursive(String_View path) noexcept;
[[nodiscard]] NOSTD_API File_Error delete_directory(String_View path) noexcept;

// Deletes children first. A symlink is removed and its target is left alone.
[[nodiscard]] NOSTD_API File_Error delete_directory_recursive(String_View path) noexcept;

[[nodiscard]] NOSTD_API File_Error visit_directory(
        String_View path,
        Directory_Visitor visitor,
        void *user,
        Visit_Options options = {}) noexcept;

template <Is_Directory_Visitor Visitor>
[[nodiscard]] inline File_Error visit_directory(
        String_View path,
        Visitor &&visitor,
        Visit_Options options = {}) noexcept {
    using Object = Remove_CVRef_Type<Visitor>;
    const Directory_Visitor call = [](const Directory_Entry &entry, void *user) noexcept -> Visit_Result {
        return (*static_cast<Object *>(user))(entry);
    };
    return visit_directory(path, call, &visitor, options);
}

// Appends full paths. Each string uses `allocator`; the caller destroys them.
[[nodiscard]] NOSTD_API File_Error list_directory(
        String_View path,
        Array<String> *paths,
        Visit_Options options = {},
        Allocator allocator = get_allocator()) noexcept;

// --- Paths ---

[[nodiscard]] constexpr bool is_path_separator(char unit) noexcept {
    return unit == '/' || unit == '\\';
}

namespace detail {

[[nodiscard]] constexpr bool is_drive_letter(char unit) noexcept {
    return (unit >= 'A' && unit <= 'Z') || (unit >= 'a' && unit <= 'z');
}

// Bytes at the front that are the root: "/", "C:", "C:/", or "//server/share".
[[nodiscard]] constexpr usize path_root_length(String_View path) noexcept {
    if (is_empty(path)) return 0;

    const char *data = path.data;
    const usize size = path.size;
    if (size >= 2 && is_drive_letter(data[0]) && data[1] == ':') {
        if (size >= 3 && is_path_separator(data[2])) return 3;
        return 2;
    }
    if (!is_path_separator(data[0])) return 0;
    if (size < 2 || !is_path_separator(data[1])) return 1;

    usize cursor = 2;
    while (cursor < size && !is_path_separator(data[cursor])) {
        cursor += 1;
    }
    if (cursor == 2 || cursor >= size) return cursor == 2 ? 1 : cursor;
    cursor += 1;
    while (cursor < size && !is_path_separator(data[cursor])) {
        cursor += 1;
    }
    return cursor;
}

} // namespace detail

[[nodiscard]] constexpr bool is_absolute_path(String_View path) noexcept {
    if (is_empty(path)) return false;
    if (is_path_separator(path.data[0])) return true;
    return path.size >= 3 &&
            detail::is_drive_letter(path.data[0]) &&
            path.data[1] == ':' &&
            is_path_separator(path.data[2]);
}

constexpr void append_path(String *path, String_View part) noexcept {
    NOSTD_ASSERT(path != nullptr);
    if (is_empty(part)) return;
    if (is_absolute_path(part)) {
        clear(path);
        append(path, part);
        return;
    }

    while (!is_empty(part) && is_path_separator(part.data[0])) {
        advance(&part, 1);
    }
    if (is_empty(part)) return;
    if (!is_empty(*path) && !is_path_separator(path->data[path->size - 1])) append(path, '/');
    append(path, part);
}

[[nodiscard]] constexpr String join_paths(
        String_View left,
        String_View right,
        Allocator allocator = get_allocator()) noexcept {
    String path = create_string(left, allocator);
    append_path(&path, right);
    return path;
}

// Collapses separators to '/', drops "." and a trailing slash, and resolves "..".
// A leading ".." on a relative path stays. This does not touch the filesystem.
constexpr void normalize_path(String *path) noexcept {
    NOSTD_ASSERT(path != nullptr);
    if (path->size == 0) return;
    NOSTD_ASSERT(path->data != nullptr);

    const bool absolute = is_absolute_path(*path);
    const usize root    = detail::path_root_length(*path);
    usize read          = 0;
    usize write         = 0;
    while (read < root) {
        const char unit     = path->data[read];
        path->data[write]   = is_path_separator(unit) ? '/' : unit;
        read += 1;
        write += 1;
    }

    while (read < path->size) {
        if (is_path_separator(path->data[read])) {
            read += 1;
            continue;
        }

        const usize start = read;
        while (read < path->size && !is_path_separator(path->data[read])) {
            read += 1;
        }
        const usize length = read - start;
        if (length == 1 && path->data[start] == '.') continue;
        if (length == 2 && path->data[start] == '.' && path->data[start + 1] == '.') {
            if (write <= root) {
                if (!absolute) {
                    if (write > 0 && path->data[write - 1] != '/') path->data[write++] = '/';
                    path->data[write++] = '.';
                    path->data[write++] = '.';
                }
                continue;
            }
            while (write > root && path->data[write - 1] != '/') {
                write -= 1;
            }
            if (write > root && path->data[write - 1] == '/') write -= 1;
            continue;
        }

        const bool glue_to_drive = write == root && root >= 2 && path->data[root - 1] == ':';
        const bool need_slash    = !glue_to_drive && write > 0 && path->data[write - 1] != '/';
        NOSTD_ASSERT(!need_slash || write < start);
        if (need_slash) path->data[write++] = '/';
        for (usize index = 0; index < length; index += 1) {
            path->data[write + index] = path->data[start + index];
        }
        write += length;
    }

    path->size = write;
    path->data[path->size] = '\0';
}

[[nodiscard]] NOSTD_API File_Error get_absolute_path(
        String_View path,
        String *out,
        Allocator allocator = get_allocator()) noexcept;

[[nodiscard]] NOSTD_API File_Error get_working_directory(
        String *out,
        Allocator allocator = get_allocator()) noexcept;

[[nodiscard]] NOSTD_API File_Error set_working_directory(String_View path) noexcept;

[[nodiscard]] constexpr String_View get_file_name(String_View path) noexcept {
    if (is_empty(path)) return {};

    const usize root = detail::path_root_length(path);
    usize end        = path.size;
    while (end > root && is_path_separator(path.data[end - 1])) {
        end -= 1;
    }
    if (end <= root) return {};

    usize start = end;
    while (start > root && !is_path_separator(path.data[start - 1])) {
        start -= 1;
    }
    return create_string_view(path.data + start, end - start);
}

[[nodiscard]] constexpr String_View get_extension(String_View path) noexcept {
    const String_View name = get_file_name(path);
    if (is_empty(name)) return {};

    usize dot = name.size;
    for (usize index = name.size; index > 0; index -= 1) {
        if (name.data[index - 1] == '.') {
            dot = index - 1;
            break;
        }
    }
    if (dot == name.size || dot == 0) return {};
    return create_string_view(name.data + dot + 1, name.size - dot - 1);
}

[[nodiscard]] constexpr String_View get_stem(String_View path) noexcept {
    const String_View name = get_file_name(path);
    if (is_empty(name)) return {};

    const String_View extension = get_extension(path);
    if (is_empty(extension)) return name;
    return create_string_view(name.data, name.size - extension.size - 1);
}

[[nodiscard]] constexpr String_View get_parent(String_View path) noexcept {
    if (is_empty(path)) return {};

    const usize root = detail::path_root_length(path);
    usize end        = path.size;
    while (end > root && is_path_separator(path.data[end - 1])) {
        end -= 1;
    }
    if (end <= root) return create_string_view(path.data, root);

    usize cursor = end;
    while (cursor > root && !is_path_separator(path.data[cursor - 1])) {
        cursor -= 1;
    }
    if (cursor <= root) {
        if (root == 0) return {};
        return create_string_view(path.data, root);
    }
    return create_string_view(path.data, cursor - 1);
}

} // namespace nostd
