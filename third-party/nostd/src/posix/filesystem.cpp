#include "filesystem.hpp"

#include <nostd/assert.hpp>
#include <nostd/mem/temporary_storage.hpp>
#include <nostd/native.hpp>
#include <nostd/string.hpp>
#include <nostd/string_view.hpp>

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

namespace nostd::posix {

namespace {

constexpr usize IO_CHUNK = 0x40000000u;

[[nodiscard]] File_Error to_file_error(u32 native_code) noexcept {
    switch (native_code) {
        case 0:         return File_Error::NONE;
        case ENOENT:    return File_Error::NOT_FOUND;
        case EACCES:
        case EPERM:
        case EROFS:     return File_Error::ACCESS_DENIED;
        case EEXIST:    return File_Error::ALREADY_EXISTS;
        case ENOTDIR:   return File_Error::NOT_A_DIRECTORY;
        case EISDIR:    return File_Error::IS_A_DIRECTORY;
        case ENOTEMPTY: return File_Error::DIRECTORY_NOT_EMPTY;
        case EBUSY:
        case ETXTBSY:   return File_Error::IN_USE;
        case ENOSPC:
        case EDQUOT:
        case ENOMEM:    return File_Error::NO_SPACE;
        case EMFILE:
        case ENFILE:    return File_Error::TOO_MANY_OPEN_FILES;
        case ENAMETOOLONG:
        case EINVAL:
        case ELOOP:     return File_Error::INVALID_PATH;
        default:        return File_Error::UNKNOWN;
    }
}

[[nodiscard]] File_Error last_error() noexcept {
    return to_file_error(get_last_error());
}

[[nodiscard]] File_Type type_from_mode(unsigned mode) noexcept {
    if (S_ISLNK(mode)) return File_Type::SYMLINK;
    if (S_ISDIR(mode)) return File_Type::DIRECTORY;
    if (S_ISREG(mode)) return File_Type::FILE;
    return File_Type::OTHER;
}

[[nodiscard]] File_Error copy_bytes(int from, int to) noexcept {
    u8 buffer[8192];
    while (true) {
        const auto got = ::read(from, buffer, sizeof(buffer));
        if (got < 0) {
            if (errno == EINTR) continue;
            return last_error();
        }
        if (got == 0) break;

        usize pending = static_cast<usize>(got);
        u8 *pointer   = buffer;
        while (pending > 0) {
            const auto written = ::write(to, pointer, pending);
            if (written < 0) {
                if (errno == EINTR) continue;
                return last_error();
            }
            if (written == 0) return File_Error::NO_SPACE;
            pointer += written;
            pending -= static_cast<usize>(written);
        }
    }

    struct stat status = {};
    if (::fstat(from, &status) == 0) ::fchmod(to, status.st_mode & 0777);
    return File_Error::NONE;
}

[[nodiscard]] File_Error copy_descriptors(int from, int to) noexcept {
    const Copy_Status status = native::copy_contents(from, to);
    if (status == Copy_Status::DONE) return File_Error::NONE;
    if (status == Copy_Status::FAILED) return last_error();
    if (::lseek(from, 0, SEEK_SET) < 0) return last_error();
    if (::ftruncate(to, 0) != 0) return last_error();
    return copy_bytes(from, to);
}

} // namespace

File_Error open_file(File *file, String_View path, File_Mode mode, bool sequential) noexcept {
    NOSTD_ASSERT(file != nullptr);
    NOSTD_ASSERT(file->handle == 0);
    if (is_empty(path)) return File_Error::INVALID_PATH;

    NOSTD_TEMPORARY_SCOPE();
    const Native_Path native = to_native_path(path);

    int flags = O_CLOEXEC;
    switch (mode) {
        using enum File_Mode;
        case READ:       flags |= O_RDONLY; break;
        case WRITE:      flags |= O_WRONLY | O_CREAT | O_TRUNC; break;
        case APPEND:     flags |= O_WRONLY | O_CREAT | O_APPEND; break;
        case READ_WRITE: flags |= O_RDWR; break;
        case CREATE_EXCLUSIVE: flags |= O_WRONLY | O_CREAT | O_EXCL; break;
    }

    const int fd = ::open(native.data, flags, 0666);
    if (fd < 0) return last_error();
    if (sequential) native::advise_sequential(fd);
    file->handle = to_stored_handle(fd);
    return File_Error::NONE;
}

void close_file(const File &file) noexcept {
    ::close(to_file_handle(file.handle));
}

File_Error read_file(File *file, void *data, usize bytes, usize *bytes_read) noexcept {
    auto *pointer   = static_cast<u8 *>(data);
    usize remaining = bytes;
    while (remaining > 0) {
        const usize chunk = remaining > IO_CHUNK ? IO_CHUNK : remaining;
        const auto got    = ::read(to_file_handle(file->handle), pointer, chunk);
        if (got < 0) {
            if (errno == EINTR) continue;
            return last_error();
        }
        if (got == 0) return File_Error::NONE;
        pointer += got;
        remaining -= static_cast<usize>(got);
        *bytes_read += static_cast<usize>(got);
        if (static_cast<usize>(got) < chunk) return File_Error::NONE;
    }
    return File_Error::NONE;
}

File_Error write_file(File *file, const void *data, usize bytes) noexcept {
    const auto *pointer = static_cast<const u8 *>(data);
    usize remaining     = bytes;
    while (remaining > 0) {
        const usize chunk  = remaining > IO_CHUNK ? IO_CHUNK : remaining;
        const auto written = ::write(to_file_handle(file->handle), pointer, chunk);
        if (written < 0) {
            if (errno == EINTR) continue;
            return last_error();
        }
        if (written == 0) return File_Error::NO_SPACE;
        pointer += written;
        remaining -= static_cast<usize>(written);
    }
    return File_Error::NONE;
}

File_Error seek_file(File *file, s64 offset, Seek_Origin origin) noexcept {
    int whence = SEEK_SET;
    switch (origin) {
        using enum Seek_Origin;
        case START:   whence = SEEK_SET; break;
        case CURRENT: whence = SEEK_CUR; break;
        case END:     whence = SEEK_END; break;
    }
    const off_t native_offset = static_cast<off_t>(offset);
    if (static_cast<s64>(native_offset) != offset) return File_Error::UNKNOWN;
    if (::lseek(to_file_handle(file->handle), native_offset, whence) < 0) return last_error();
    return File_Error::NONE;
}

File_Error sync_file(File *file) noexcept {
    if (::fsync(to_file_handle(file->handle)) != 0) return last_error();
    return File_Error::NONE;
}

File_Error get_file_position(const File &file, u64 *position) noexcept {
    const off_t result = ::lseek(to_file_handle(file.handle), 0, SEEK_CUR);
    if (result < 0) return last_error();
    *position = static_cast<u64>(result);
    return File_Error::NONE;
}

File_Error get_file_size(const File &file, u64 *size) noexcept {
    struct stat status = {};
    if (::fstat(to_file_handle(file.handle), &status) != 0) return last_error();
    if (status.st_size < 0) return File_Error::UNKNOWN;
    *size = static_cast<u64>(status.st_size);
    return File_Error::NONE;
}

File_Error get_path_info(String_View path, File_Info *info) noexcept {
    NOSTD_TEMPORARY_SCOPE();
    const Native_Path native = to_native_path(path);

    struct stat status = {};
    if (::lstat(native.data, &status) != 0) return last_error();
    if (status.st_size < 0) return File_Error::UNKNOWN;
    info->size              = static_cast<u64>(status.st_size);
    info->modification_time = native::get_modification_time(status);
    info->type              = type_from_mode(status.st_mode);
    return File_Error::NONE;
}

File_Error delete_file(String_View path) noexcept {
    NOSTD_TEMPORARY_SCOPE();
    const Native_Path native = to_native_path(path);
    if (::unlink(native.data) != 0) return last_error();
    return File_Error::NONE;
}

File_Error delete_link(String_View path) noexcept {
    return posix::delete_file(path);
}

File_Error move_path(String_View from, String_View to) noexcept {
    NOSTD_TEMPORARY_SCOPE();
    const Native_Path source      = to_native_path(from);
    const Native_Path destination = to_native_path(to);
    if (!native::rename_native_path(source.data, destination.data)) return last_error();
    return File_Error::NONE;
}

File_Error copy_file(String_View from, String_View to) noexcept {
    NOSTD_TEMPORARY_SCOPE();
    const Native_Path source      = to_native_path(from);
    const Native_Path destination = to_native_path(to);

    const int input = ::open(source.data, O_RDONLY | O_CLOEXEC);
    if (input < 0) return last_error();
    const int output = ::open(destination.data, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0666);
    if (output < 0) {
        const File_Error error = last_error();
        ::close(input);
        return error;
    }
    const File_Error error = copy_descriptors(input, output);
    ::close(output);
    ::close(input);
    return error;
}

File_Error map_file(Mapped_File *mapped, String_View path) noexcept {
    NOSTD_TEMPORARY_SCOPE();
    const Native_Path native = to_native_path(path);

    const int fd = ::open(native.data, O_RDONLY | O_CLOEXEC);
    if (fd < 0) return last_error();

    struct stat status = {};
    if (::fstat(fd, &status) != 0) {
        const File_Error error = last_error();
        ::close(fd);
        return error;
    }
    if (status.st_size <= 0) {
        ::close(fd);
        return File_Error::NONE;
    }
    if (static_cast<u64>(status.st_size) > USIZE_MAX) {
        ::close(fd);
        return File_Error::UNKNOWN;
    }

    void *view = ::mmap(nullptr, static_cast<size_t>(status.st_size), PROT_READ, MAP_PRIVATE, fd, 0);
    ::close(fd);
    if (view == MAP_FAILED) return last_error();

    mapped->data = static_cast<const char *>(view);
    mapped->size = static_cast<usize>(status.st_size);
    return File_Error::NONE;
}

void unmap_file(const Mapped_File &mapped) noexcept {
    ::munmap(const_cast<char *>(mapped.data), mapped.size);
}

File_Error make_directory(String_View path) noexcept {
    NOSTD_TEMPORARY_SCOPE();
    const Native_Path native = to_native_path(path);
    if (::mkdir(native.data, 0755) == 0) return File_Error::NONE;
    return last_error();
}

File_Error delete_directory(String_View path) noexcept {
    NOSTD_TEMPORARY_SCOPE();
    const Native_Path native = to_native_path(path);
    if (::rmdir(native.data) != 0) return last_error();
    return File_Error::NONE;
}

File_Error read_directory(String_View path, Directory_Callback callback, void *user) noexcept {
    NOSTD_ASSERT(callback != nullptr);
    NOSTD_TEMPORARY_SCOPE();
    const Native_Path native = to_native_path(path);

    DIR *directory = ::opendir(native.data);
    if (directory == nullptr) return last_error();
    const int descriptor = ::dirfd(directory);

    File_Error error = File_Error::NONE;
    while (true) {
        errno = 0;
        dirent *entry = ::readdir(directory);
        if (entry == nullptr) {
            if (errno != 0) error = last_error();
            break;
        }

        const String_View name = static_cast<const char *>(entry->d_name);
        File_Type type         = File_Type::OTHER;
        switch (entry->d_type) {
            case DT_REG: type = File_Type::FILE; break;
            case DT_DIR: type = File_Type::DIRECTORY; break;
            case DT_LNK: type = File_Type::SYMLINK; break;
            case DT_UNKNOWN: type = File_Type::NONE; break;
            default: type = File_Type::OTHER; break;
        }
        if (type == File_Type::NONE) {
            struct stat status = {};
            if (::fstatat(descriptor, entry->d_name, &status, AT_SYMLINK_NOFOLLOW) == 0) {
                type = type_from_mode(status.st_mode);
            } else {
                type = File_Type::OTHER;
            }
        }

        callback(name, type, user);
    }

    ::closedir(directory);
    return error;
}

bool is_directory_target(String_View path) noexcept {
    NOSTD_TEMPORARY_SCOPE();
    const Native_Path native = to_native_path(path);
    struct stat status = {};
    if (::stat(native.data, &status) != 0) return false;
    return S_ISDIR(status.st_mode);
}

File_Error get_absolute_path(String_View path, String *out, Allocator allocator) noexcept {
    if (is_absolute_path(path)) {
        init(out, allocator);
        append(out, path);
    } else {
        const File_Error error = posix::get_working_directory(out, allocator);
        if (error != File_Error::NONE) return error;
        append_path(out, path);
    }
    normalize_path(out);
    return File_Error::NONE;
}

File_Error get_working_directory(String *out, Allocator allocator) noexcept {
    init(out, allocator, 256);
    while (true) {
        if (::getcwd(out->data, out->capacity + 1) != nullptr) {
            out->size = cstring_length(out->data);
            return File_Error::NONE;
        }
        if (errno != ERANGE) {
            const File_Error error = last_error();
            destroy(out);
            return error;
        }
        reserve(out, out->capacity > 0 ? out->capacity * 2 : 256);
    }
}

File_Error set_working_directory(String_View path) noexcept {
    NOSTD_TEMPORARY_SCOPE();
    const Native_Path native = to_native_path(path);
    if (::chdir(native.data) != 0) return last_error();
    return File_Error::NONE;
}

} // namespace nostd::posix
