#pragma once

#include <nostd/filesystem.hpp>

namespace nostd::windows {

// `name` views temporary storage and dies when read_directory returns.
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

} // namespace nostd::windows
