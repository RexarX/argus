#pragma once

#include <nostd/native.hpp>
#include <nostd/platform.hpp>
#include <nostd/detail/string_view_type.hpp>
#include <nostd/types.hpp>

namespace nostd {

enum class Standard_Stream : u8 {
    STDIN,
    STDOUT,
    STDERR,
};

inline constexpr auto STDIN  = Standard_Stream::STDIN;
inline constexpr auto STDOUT = Standard_Stream::STDOUT;
inline constexpr auto STDERR = Standard_Stream::STDERR;

NOSTD_API usize write(Standard_Stream stream, const void *data, usize bytes) noexcept;
NOSTD_API usize write(Standard_Stream stream, String_View text) noexcept;

inline usize write_stdout(String_View text) noexcept {
    return write(STDOUT, text);
}

inline usize write_stderr(String_View text) noexcept {
    return write(STDERR, text);
}

NOSTD_API usize write_wide(Standard_Stream stream, const wchar *data, usize size) noexcept;

inline usize write_wide(Standard_Stream stream, String_ViewW text) noexcept {
    if (is_empty(text)) [[unlikely]] {
        return 0;
    }
    return write_wide(stream, text.data, text.size);
}

NOSTD_API usize read(Standard_Stream stream, void *data, usize bytes) noexcept;


// Standard stream writes are unbuffered. Returns whether the native output handle is open.
NOSTD_API bool flush(Standard_Stream stream) noexcept;

inline bool flush_stdout() noexcept {
    return flush(STDOUT);
}

inline bool flush_stderr() noexcept {
    return flush(STDERR);
}

[[nodiscard]] NOSTD_API native::File_Handle get_native_handle(Standard_Stream stream) noexcept;

} // namespace nostd
