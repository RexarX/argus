#include <nostd/filesystem.hpp>

#include <nostd/array.hpp>
#include <nostd/assert.hpp>
#include <nostd/format.hpp>
#include <nostd/mem/allocator.hpp>
#include <nostd/mem/common.hpp>
#include <nostd/native.hpp>
#include <nostd/panic.hpp>
#include <nostd/slice.hpp>
#include <nostd/string.hpp>
#include <nostd/string_view.hpp>
#include <nostd/types.hpp>

#if NOSTD_OS_WINDOWS
#include "windows/filesystem.hpp"
#else
#include "posix/filesystem.hpp"
#endif

namespace nostd {

namespace {

constexpr usize FILE_READ_MINIMUM = 4096;

[[nodiscard]] File_Error read_rest(File *file, String *out) noexcept {
    u64 reported = 0;
    const bool known_size = get_size(*file, &reported) == File_Error::NONE && reported > 0 && reported <= USIZE_MAX;
    if (known_size) reserve(out, static_cast<usize>(reported));

    bool probing = known_size;
    while (true) {
        if (out->capacity == 0) {
            u8 extra  = 0;
            usize got = 0;
            const File_Error error = read(file, &extra, 1, &got);
            if (error != File_Error::NONE) return error;
            if (got == 0) return File_Error::NONE;
            reserve(out, FILE_READ_MINIMUM);
            out->data[0] = static_cast<char>(extra);
            out->size    = 1;
            continue;
        }

        if (out->size == out->capacity) {
            if (probing) {
                u8 extra  = 0;
                usize got = 0;
                const File_Error error = read(file, &extra, 1, &got);
                if (error != File_Error::NONE) return error;
                if (got == 0) break;
                probing = false;
                reserve(out, grow_capacity(out->capacity, out->size + 1, FILE_READ_MINIMUM));
                out->data[out->size] = static_cast<char>(extra);
                out->size += 1;
                continue;
            }
            reserve(out, grow_capacity(out->capacity, out->size + 1, FILE_READ_MINIMUM));
        }

        usize got = 0;
        const usize room       = out->capacity - out->size;
        const File_Error error = read(file, out->data + out->size, room, &got);
        if (error != File_Error::NONE) return error;
        out->size += got;
        if (got < room) break;
    }

    if (out->data != nullptr) out->data[out->size] = '\0';
    return File_Error::NONE;
}

struct Stored_Entry {
    String name;
    File_Type type = File_Type::NONE;
};

void destroy_entries(Array<Stored_Entry> *entries) noexcept {
    for (usize index = 0; index < entries->size; index += 1) {
        destroy(&entries->data[index].name);
    }
    destroy(entries);
}

[[nodiscard]] constexpr bool is_dot_name(String_View name) noexcept {
    return name == "." || name == "..";
}

void store_child(String_View name, File_Type type, void *user) noexcept {
    if (is_dot_name(name)) return;
    auto *entries = static_cast<Array<Stored_Entry> *>(user);
    Stored_Entry entry{};
    entry.name = create_string(name);
    entry.type = type;
    append(entries, entry);
}

[[nodiscard]] File_Error list_children(String_View path, Array<Stored_Entry> *entries) noexcept {
    return native::read_directory(path, store_child, entries);
}

[[nodiscard]] bool should_descend(String_View path, File_Type type, Visit_Options options) noexcept {
    if (!options.recursive) return false;
    if (type == File_Type::DIRECTORY) return true;
    if (type == File_Type::SYMLINK && options.follow_symlinks) return native::is_directory_target(path);
    return false;
}

[[nodiscard]] File_Error visit_at(
        String *full,
        Directory_Visitor visitor,
        void *user,
        Visit_Options options,
        bool *stopped) noexcept {
    Array<Stored_Entry> entries{};
    init(&entries);
    File_Error error = list_children(*full, &entries);
    if (error != File_Error::NONE) {
        destroy_entries(&entries);
        return error;
    }

    for (usize index = 0; index < entries.size; index += 1) {
        const usize mark = full->size;
        if (full->size > 0 && !is_path_separator(full->data[full->size - 1])) append(full, '/');
        const usize name_at = full->size;
        append(full, entries.data[index].name);

        Directory_Entry entry{};
        entry.name = create_string_view(full->data + name_at, entries.data[index].name.size);
        entry.path = create_string_view(full->data, full->size);
        entry.type = entries.data[index].type;

        const Visit_Result result = visitor(entry, user);
        if (result == Visit_Result::STOP) {
            *stopped = true;
            truncate(full, mark);
            break;
        }

        if (result != Visit_Result::SKIP && should_descend(entry.path, entry.type, options)) {
            error = visit_at(full, visitor, user, options, stopped);
        }
        truncate(full, mark);
        if (error != File_Error::NONE || *stopped) break;
    }

    destroy_entries(&entries);
    return error;
}

[[nodiscard]] File_Error delete_one(String_View path, File_Type type) noexcept;

[[nodiscard]] File_Error delete_tree(String_View path) noexcept {
    File_Info info{};
    const File_Error info_error = get_file_info(path, &info);
    if (info_error != File_Error::NONE) return info_error;
    if (info.type != File_Type::DIRECTORY) return delete_one(path, info.type);

    Array<Stored_Entry> entries{};
    init(&entries);
    File_Error error = list_children(path, &entries);
    if (error != File_Error::NONE) {
        destroy_entries(&entries);
        return error;
    }

    for (usize index = 0; index < entries.size; index += 1) {
        String child = join_paths(path, entries.data[index].name);
        if (entries.data[index].type == File_Type::DIRECTORY) {
            error = delete_tree(child);
        } else {
            error = delete_one(child, entries.data[index].type);
        }
        destroy(&child);
        if (error != File_Error::NONE) break;
    }

    destroy_entries(&entries);
    if (error != File_Error::NONE) return error;
    return delete_directory(path);
}

[[nodiscard]] File_Error delete_one(String_View path, File_Type type) noexcept {
    if (type == File_Type::DIRECTORY) return delete_tree(path);
    if (type == File_Type::SYMLINK) return native::delete_link(path);
    return delete_file(path);
}

Visit_Result list_one(const Directory_Entry &entry, void *user) noexcept {
    auto *paths = static_cast<Array<String> *>(user);
    String copy = create_string(entry.path, paths->allocator);
    append(paths, copy);
    return Visit_Result::CONTINUE;
}

} // namespace

File_Error open(File *file, String_View path, File_Mode mode) noexcept {
    return native::open_file(file, path, mode, false);
}

void close(File *file) noexcept {
    NOSTD_ASSERT(file != nullptr);
    if (file->handle == 0) return;

    native::close_file(*file);
    file->handle = 0;
}

File_Error read(File *file, void *data, usize bytes, usize *bytes_read) noexcept {
    NOSTD_ASSERT(file != nullptr);
    NOSTD_ASSERT(is_open(*file));
    NOSTD_ASSERT(bytes_read != nullptr);
    NOSTD_ASSERT(data != nullptr || bytes == 0);

    *bytes_read = 0;
    if (bytes == 0) return File_Error::NONE;
    return native::read_file(file, data, bytes, bytes_read);
}

File_Error write(File *file, const void *data, usize bytes) noexcept {
    NOSTD_ASSERT(file != nullptr);
    NOSTD_ASSERT(is_open(*file));
    NOSTD_ASSERT(data != nullptr || bytes == 0);
    if (bytes == 0) return File_Error::NONE;

    return native::write_file(file, data, bytes);
}

File_Error seek(File *file, s64 offset, Seek_Origin origin) noexcept {
    NOSTD_ASSERT(file != nullptr);
    NOSTD_ASSERT(is_open(*file));
    return native::seek_file(file, offset, origin);
}

File_Error sync_to_disk(File *file) noexcept {
    NOSTD_ASSERT(file != nullptr);
    NOSTD_ASSERT(is_open(*file));
    return native::sync_file(file);
}

File_Error get_position(const File &file, u64 *position) noexcept {
    NOSTD_ASSERT(is_open(file));
    NOSTD_ASSERT(position != nullptr);
    return native::get_file_position(file, position);
}

File_Error get_size(const File &file, u64 *size) noexcept {
    NOSTD_ASSERT(is_open(file));
    NOSTD_ASSERT(size != nullptr);
    return native::get_file_size(file, size);
}

File_Error read_entire_file(String_View path, String *out, Allocator allocator) noexcept {
    NOSTD_ASSERT(out != nullptr);
    NOSTD_ASSERT(out->data == nullptr);

    File file{};
    const File_Error opened = native::open_file(&file, path, File_Mode::READ, true);
    if (opened != File_Error::NONE) return opened;

    const File_Error error = read_entire_file(&file, out, allocator);
    close(&file);
    return error;
}

File_Error read_entire_file(File *file, String *out, Allocator allocator) noexcept {
    NOSTD_ASSERT(file != nullptr);
    NOSTD_ASSERT(is_open(*file));
    NOSTD_ASSERT(out != nullptr);
    NOSTD_ASSERT(out->data == nullptr);
    NOSTD_ASSERT(is_valid(allocator));

    init(out, allocator);
    const File_Error error = read_rest(file, out);
    if (error != File_Error::NONE) {
        destroy(out);
        return error;
    }
    return File_Error::NONE;
}

File_Error write_entire_file(String_View path, const void *data, usize bytes) noexcept {
    NOSTD_ASSERT(data != nullptr || bytes == 0);

    File file{};
    const File_Error opened = open(&file, path, File_Mode::WRITE);
    if (opened != File_Error::NONE) return opened;
    const File_Error error = write(&file, data, bytes);
    close(&file);
    return error;
}

File_Error append_to_file(String_View path, const void *data, usize bytes) noexcept {
    NOSTD_ASSERT(data != nullptr || bytes == 0);

    File file{};
    const File_Error opened = open(&file, path, File_Mode::APPEND);
    if (opened != File_Error::NONE) return opened;
    const File_Error error = write(&file, data, bytes);
    close(&file);
    return error;
}

File_Error get_file_info(String_View path, File_Info *info) noexcept {
    NOSTD_ASSERT(info != nullptr);
    if (is_empty(path)) return File_Error::INVALID_PATH;
    return native::get_path_info(path, info);
}

File_Error delete_file(String_View path) noexcept {
    if (is_empty(path)) return File_Error::INVALID_PATH;
    return native::delete_file(path);
}

File_Error move_path(String_View from, String_View to) noexcept {
    if (is_empty(from) || is_empty(to)) return File_Error::INVALID_PATH;
    return native::move_path(from, to);
}

File_Error copy_file(String_View from, String_View to) noexcept {
    if (is_empty(from) || is_empty(to)) return File_Error::INVALID_PATH;
    return native::copy_file(from, to);
}

bool path_exists(String_View path) noexcept {
    File_Info info{};
    return get_file_info(path, &info) == File_Error::NONE;
}

bool is_file(String_View path) noexcept {
    File_Info info{};
    return get_file_info(path, &info) == File_Error::NONE && info.type == File_Type::FILE;
}

bool is_directory(String_View path) noexcept {
    File_Info info{};
    return get_file_info(path, &info) == File_Error::NONE && info.type == File_Type::DIRECTORY;
}

File_Error map_file(Mapped_File *mapped, String_View path) noexcept {
    NOSTD_ASSERT(mapped != nullptr);
    NOSTD_ASSERT(mapped->data == nullptr);

    *mapped = {};
    if (is_empty(path)) return File_Error::INVALID_PATH;
    return native::map_file(mapped, path);
}

void unmap_file(Mapped_File *mapped) noexcept {
    NOSTD_ASSERT(mapped != nullptr);
    if (mapped->data != nullptr) native::unmap_file(*mapped);
    *mapped = {};
}

File_Error make_directory(String_View path) noexcept {
    if (is_empty(path)) return File_Error::INVALID_PATH;

    const File_Error error = native::make_directory(path);
    if (error == File_Error::NONE) return File_Error::NONE;
    if (error != File_Error::ALREADY_EXISTS) return error;

    File_Info info{};
    if (get_file_info(path, &info) == File_Error::NONE && info.type == File_Type::DIRECTORY) {
        return File_Error::NONE;
    }
    return File_Error::ALREADY_EXISTS;
}

File_Error make_directory_recursive(String_View path) noexcept {
    const File_Error error = make_directory(path);
    if (error == File_Error::NONE || error != File_Error::NOT_FOUND) return error;

    const String_View parent = get_parent(path);
    if (is_empty(parent) || parent.size >= path.size) return error;

    const File_Error parent_error = make_directory_recursive(parent);
    if (parent_error != File_Error::NONE) return parent_error;
    return make_directory(path);
}

File_Error delete_directory(String_View path) noexcept {
    if (is_empty(path)) return File_Error::INVALID_PATH;
    return native::delete_directory(path);
}

File_Error delete_directory_recursive(String_View path) noexcept {
    return delete_tree(path);
}

File_Error visit_directory(String_View path, Directory_Visitor visitor, void *user, Visit_Options options) noexcept {
    NOSTD_ASSERT(visitor != nullptr);
    if (is_empty(path)) return File_Error::INVALID_PATH;

    String full{};
    init(&full);
    append(&full, path);

    bool stopped           = false;
    const File_Error error = visit_at(&full, visitor, user, options, &stopped);
    destroy(&full);
    return error;
}

File_Error list_directory(String_View path, Array<String> *paths, Visit_Options options, Allocator allocator) noexcept {
    NOSTD_ASSERT(paths != nullptr);
    NOSTD_ASSERT(is_valid(allocator));

    if (paths->data == nullptr) init(paths, 0, allocator);
    return visit_directory(path, list_one, paths, options);
}

File_Error get_absolute_path(String_View path, String *out, Allocator allocator) noexcept {
    NOSTD_ASSERT(out != nullptr);
    NOSTD_ASSERT(out->data == nullptr);
    NOSTD_ASSERT(is_valid(allocator));

    return native::get_absolute_path(path, out, allocator);
}

File_Error get_working_directory(String *out, Allocator allocator) noexcept {
    NOSTD_ASSERT(out != nullptr);
    NOSTD_ASSERT(out->data == nullptr);
    NOSTD_ASSERT(is_valid(allocator));

    return native::get_working_directory(out, allocator);
}

File_Error set_working_directory(String_View path) noexcept {
    if (is_empty(path)) return File_Error::INVALID_PATH;
    return native::set_working_directory(path);
}

void init(Buffered_Writer *writer, File *file, usize capacity, Allocator allocator) noexcept {
    NOSTD_ASSERT(writer != nullptr);
    NOSTD_ASSERT(writer->data == nullptr);
    NOSTD_ASSERT(file != nullptr);
    NOSTD_ASSERT(capacity >= 2);
    NOSTD_ASSERT(is_valid(allocator));

    u8 *buffer = allocate_array<u8>(allocator, capacity);
    if (buffer == nullptr) [[unlikely]] {
        NOSTD_PANIC("File buffer allocation failed!");
    }

    writer->file      = file;
    writer->data      = buffer;
    writer->size      = 0;
    writer->capacity  = capacity;
    writer->allocator = allocator;
    writer->error     = File_Error::NONE;
}

void init(Buffered_Writer *writer, File *file, Slice<u8> buffer) noexcept {
    NOSTD_ASSERT(writer != nullptr);
    NOSTD_ASSERT(writer->data == nullptr);
    NOSTD_ASSERT(file != nullptr);
    NOSTD_ASSERT(buffer.data != nullptr);
    NOSTD_ASSERT(buffer.size >= 2);

    writer->file      = file;
    writer->data      = buffer.data;
    writer->size      = 0;
    writer->capacity  = buffer.size;
    writer->allocator = {};
    writer->error     = File_Error::NONE;
}

File_Error flush(Buffered_Writer *writer) noexcept {
    NOSTD_ASSERT(writer != nullptr);
    NOSTD_ASSERT(writer->file != nullptr);
    if (writer->error != File_Error::NONE) return writer->error;
    if (writer->size == 0) return File_Error::NONE;

    const File_Error error = write(writer->file, writer->data, writer->size);
    if (error != File_Error::NONE) return detail::keep_error(&writer->error, error);
    writer->size = 0;
    return File_Error::NONE;
}

File_Error write(Buffered_Writer *writer, const void *data, usize bytes) noexcept {
    NOSTD_ASSERT(writer != nullptr);
    NOSTD_ASSERT(writer->file != nullptr);
    NOSTD_ASSERT(writer->data != nullptr);
    NOSTD_ASSERT(data != nullptr || bytes == 0);
    if (writer->error != File_Error::NONE) return writer->error;
    if (bytes == 0) return File_Error::NONE;

    const auto *bytes_data = static_cast<const u8 *>(data);
    if (bytes >= writer->capacity) {
        const File_Error flushed = flush(writer);
        if (flushed != File_Error::NONE) return flushed;
        return detail::keep_error(&writer->error, write(writer->file, bytes_data, bytes));
    }

    if (writer->size + bytes > writer->capacity) {
        const File_Error flushed = flush(writer);
        if (flushed != File_Error::NONE) return flushed;
    }

    copy_memory(writer->data + writer->size, bytes_data, bytes);
    writer->size += bytes;
    return File_Error::NONE;
}

namespace detail {

bool writer_overflow(void *user, Format_Buffer *buffer, usize needed) noexcept {
    NOSTD_ASSERT(user != nullptr);
    NOSTD_ASSERT(buffer != nullptr);
    (void)needed;

    auto *writer = static_cast<Buffered_Writer *>(user);
    writer->size += buffer->size;
    buffer->size = 0;
    if (flush(writer) != File_Error::NONE) {
        buffer->error = Format_Error::WRITE_FAILED;
        return false;
    }

    buffer->data     = reinterpret_cast<char *>(writer->data);
    buffer->capacity = writer->capacity;
    return writer->capacity > 1;
}

} // namespace detail

void init(Buffered_Reader *reader, File *file, usize capacity, Allocator allocator) noexcept {
    NOSTD_ASSERT(reader != nullptr);
    NOSTD_ASSERT(reader->data == nullptr);
    NOSTD_ASSERT(file != nullptr);
    NOSTD_ASSERT(capacity >= 2);
    NOSTD_ASSERT(is_valid(allocator));

    u8 *buffer = allocate_array<u8>(allocator, capacity);
    if (buffer == nullptr) [[unlikely]] {
        NOSTD_PANIC("File buffer allocation failed!");
    }

    reader->file      = file;
    reader->data      = buffer;
    reader->start     = 0;
    reader->end       = 0;
    reader->capacity  = capacity;
    reader->allocator = allocator;
    reader->error     = File_Error::NONE;
}

void init(Buffered_Reader *reader, File *file, Slice<u8> buffer) noexcept {
    NOSTD_ASSERT(reader != nullptr);
    NOSTD_ASSERT(reader->data == nullptr);
    NOSTD_ASSERT(file != nullptr);
    NOSTD_ASSERT(buffer.data != nullptr);
    NOSTD_ASSERT(buffer.size >= 2);

    reader->file      = file;
    reader->data      = buffer.data;
    reader->start     = 0;
    reader->end       = 0;
    reader->capacity  = buffer.size;
    reader->allocator = {};
    reader->error     = File_Error::NONE;
}

namespace {

[[nodiscard]] File_Error fill_reader(Buffered_Reader *reader) noexcept {
    if (reader->error != File_Error::NONE) return reader->error;

    if (reader->start == reader->end) {
        reader->start = 0;
        reader->end   = 0;
    } else if (reader->start > 0) {
        const usize count = reader->end - reader->start;
        move_memory(reader->data, reader->data + reader->start, count);
        reader->start = 0;
        reader->end   = count;
    }

    if (reader->end == reader->capacity) return File_Error::NONE;

    usize got              = 0;
    const File_Error error = read(reader->file, reader->data + reader->end, reader->capacity - reader->end, &got);
    if (error != File_Error::NONE) return detail::keep_error(&reader->error, error);
    reader->end += got;
    return File_Error::NONE;
}

} // namespace

File_Error read(Buffered_Reader *reader, void *data, usize bytes, usize *bytes_read) noexcept {
    NOSTD_ASSERT(reader != nullptr);
    NOSTD_ASSERT(reader->file != nullptr);
    NOSTD_ASSERT(reader->data != nullptr);
    NOSTD_ASSERT(bytes_read != nullptr);
    NOSTD_ASSERT(data != nullptr || bytes == 0);

    *bytes_read = 0;
    if (reader->error != File_Error::NONE) return reader->error;
    if (bytes == 0) return File_Error::NONE;

    auto *destination = static_cast<u8 *>(data);
    usize copied      = 0;
    while (copied < bytes) {
        if (reader->start == reader->end) {
            const File_Error error = fill_reader(reader);
            if (error != File_Error::NONE) return error;
            if (reader->start == reader->end) break;
        }

        const usize available = reader->end - reader->start;
        const usize take      = available < bytes - copied ? available : bytes - copied;
        copy_memory(destination + copied, reader->data + reader->start, take);
        reader->start += take;
        copied += take;
    }

    *bytes_read = copied;
    return File_Error::NONE;
}

bool read_line(Buffered_Reader *reader, String *line) noexcept {
    NOSTD_ASSERT(reader != nullptr);
    NOSTD_ASSERT(reader->data != nullptr);
    NOSTD_ASSERT(line != nullptr);
    clear(line);
    if (reader->error != File_Error::NONE) return false;

    bool any = false;
    while (true) {
        usize index = reader->start;
        while (index < reader->end) {
            if (reader->data[index] != '\n') {
                index += 1;
                continue;
            }

            const usize count = index - reader->start;
            if (count > 0) {
                append(line, create_string_view(reinterpret_cast<const char *>(reader->data + reader->start), count));
            }
            reader->start = index + 1;
            if (line->size > 0 && line->data[line->size - 1] == '\r') truncate(line, line->size - 1);
            return true;
        }

        if (reader->end > reader->start) {
            append(line, create_string_view(
                    reinterpret_cast<const char *>(reader->data + reader->start),
                    reader->end - reader->start));
            any           = true;
            reader->start = reader->end;
        }

        const File_Error error = fill_reader(reader);
        if (error != File_Error::NONE) return false;
        if (reader->start == reader->end) return any || line->size > 0;
    }
}

} // namespace nostd
