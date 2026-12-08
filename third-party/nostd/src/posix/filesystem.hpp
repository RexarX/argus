#pragma once

#include <nostd/filesystem.hpp>

namespace nostd::posix {

// `name` views storage owned by the directory stream and dies when the callback returns.
using Directory_Callback = void (*)(String_View name, File_Type type, void *user) noexcept;

[[nodiscard]] File_Error open_file(File *file, String_View path, File_Mode mode, bool sequential) noexcept;
void close_file(const File &file) noexcept;
[[nodiscard]] File_Error read_file(File *file, void *data, usize bytes, usize *bytes_read) noexcept;
[[nodiscard]] File_Error write_file(File *file, const void *data, usize bytes) noexcept;
[[nodiscard]] File_Error seek_file(File *file, s64 offset, Seek_Origin origin) noexcept;
[[nodiscard]] File_Error sync_file(File *file) noexcept;
[[nodiscard]] File_Error get_file_position(const File &file, u64 *position) noexcept;
[[nodiscard]] File_Error get_file_size(const File &file, u64 *size) noexcept;

[[nodiscard]] File_Error get_path_info(String_View path, File_Info *info) noexcept;
[[nodiscard]] File_Error delete_file(String_View path) noexcept;
[[nodiscard]] File_Error delete_link(String_View path) noexcept;
[[nodiscard]] File_Error move_path(String_View from, String_View to) noexcept;
[[nodiscard]] File_Error copy_file(String_View from, String_View to) noexcept;

[[nodiscard]] File_Error map_file(Mapped_File *mapped, String_View path) noexcept;
void unmap_file(const Mapped_File &mapped) noexcept;

[[nodiscard]] File_Error make_directory(String_View path) noexcept;
[[nodiscard]] File_Error delete_directory(String_View path) noexcept;
[[nodiscard]] File_Error read_directory(String_View path, Directory_Callback callback, void *user) noexcept;
[[nodiscard]] bool is_directory_target(String_View path) noexcept;

[[nodiscard]] File_Error get_absolute_path(String_View path, String *out, Allocator allocator) noexcept;
[[nodiscard]] File_Error get_working_directory(String *out, Allocator allocator) noexcept;
[[nodiscard]] File_Error set_working_directory(String_View path) noexcept;

} // namespace nostd::posix

// Qualified lookup ignores a using-directive, so the active OS namespace imports these names.
#define NOSTD_IMPORT_POSIX_FILESYSTEM          \
    using posix::Directory_Callback;           \
    using posix::close_file;                   \
    using posix::copy_file;                    \
    using posix::delete_directory;             \
    using posix::delete_file;                  \
    using posix::delete_link;                  \
    using posix::get_absolute_path;            \
    using posix::get_file_position;            \
    using posix::get_file_size;                \
    using posix::get_path_info;                \
    using posix::get_working_directory;        \
    using posix::is_directory_target;          \
    using posix::make_directory;               \
    using posix::map_file;                     \
    using posix::move_path;                    \
    using posix::open_file;                    \
    using posix::read_directory;               \
    using posix::read_file;                    \
    using posix::seek_file;                    \
    using posix::set_working_directory;        \
    using posix::sync_file;                    \
    using posix::unmap_file;                   \
    using posix::write_file;

#if NOSTD_OS_LINUX
namespace nostd::linux_os {
[[nodiscard]] bool rename_native_path(const char *from, const char *to) noexcept;
NOSTD_IMPORT_POSIX_FILESYSTEM
} // namespace nostd::linux_os
#elif NOSTD_OS_MACOS
namespace nostd::macos {
[[nodiscard]] bool rename_native_path(const char *from, const char *to) noexcept;
NOSTD_IMPORT_POSIX_FILESYSTEM
} // namespace nostd::macos
#endif

#undef NOSTD_IMPORT_POSIX_FILESYSTEM
