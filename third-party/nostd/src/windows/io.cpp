#include <nostd/io.hpp>

#include <nostd/assert.hpp>
#include <nostd/checked.hpp>
#include <nostd/detail/string_view_type.hpp>
#include <nostd/native.hpp>
#include <nostd/slice.hpp>
#include <nostd/types.hpp>
#include <nostd/unicode.hpp>
#include <nostd/windows.hpp>

#include "../windows_api.hpp"

namespace nostd {

namespace {

using windows::Dword;
using windows::Handle;

[[nodiscard]] bool is_invalid_handle(Handle handle) noexcept {
    return handle == nullptr || handle == windows::INVALID_HANDLE;
}

[[nodiscard]] usize write_handle(Handle handle, const void *data, usize bytes) noexcept {
    const char *pointer = static_cast<const char *>(data);
    usize remaining     = bytes;
    usize total         = 0;
    while (remaining > 0) {
        const Dword chunk = remaining > 0x40000000u ? 0x40000000u : static_cast<Dword>(remaining);
        Dword written     = 0;
        if (WriteFile(handle, pointer, chunk, &written, nullptr) != 0 && written > 0) [[likely]] {
            pointer += written;
            remaining -= written;
            total += written;
            continue;
        }
        break;
    }
    return total;
}

[[nodiscard]] usize read_handle(Handle handle, void *data, usize bytes) noexcept {
    char *pointer   = static_cast<char *>(data);
    usize remaining = bytes;
    usize total     = 0;
    while (remaining > 0) {
        const Dword chunk = remaining > 0x40000000u ? 0x40000000u : static_cast<Dword>(remaining);
        Dword got         = 0;
        if (ReadFile(handle, pointer, chunk, &got, nullptr) != 0 && got > 0) [[likely]] {
            pointer += got;
            remaining -= got;
            total += got;
            if (got < chunk) [[unlikely]] {
                break;
            }
            continue;
        }
        break;
    }
    return total;
}

[[nodiscard]] usize write_console(Handle handle, const wchar *data, usize size) noexcept {
    usize total = 0;
    while (total < size) {
        const usize remaining = size - total;
        const Dword chunk     = remaining > 32768u ? 32768u : static_cast<Dword>(remaining);
        Dword written         = 0;
        if (WriteConsoleW(handle, data + total, chunk, &written, nullptr) != 0 && written > 0) [[likely]] {
            total += written;
            continue;
        }
        break;
    }
    return total;
}

} // namespace

usize write(Standard_Stream stream, const void *data, usize bytes) noexcept {
    NOSTD_ASSERT(stream == STDOUT || stream == STDERR);
    if (bytes == 0) [[unlikely]] {
        return 0;
    }
    NOSTD_ASSERT(data != nullptr);

    const Handle handle = get_native_handle(stream);
    if (is_invalid_handle(handle)) [[unlikely]] {
        return 0;
    }
    return write_handle(handle, data, bytes);
}

usize write(Standard_Stream stream, String_View text) noexcept {
    NOSTD_ASSERT(stream == STDOUT || stream == STDERR);
    if (is_empty(text)) [[unlikely]] {
        return 0;
    }

    const Handle handle = get_native_handle(stream);
    if (is_invalid_handle(handle)) [[unlikely]] {
        return 0;
    }
    Dword mode = 0;
    if (GetConsoleMode(handle, &mode) == 0) {
        return write_handle(handle, text.data, text.size);
    }

    wchar chunk[512];
    usize chunk_size = 0;
    usize flushed    = 0;
    usize cursor     = 0;
    while (cursor < text.size) {
        const Decoded decoded = decode_utf8(Slice<const char>{text.data + cursor, text.size - cursor});
        if (decoded.size == 0) break;

        char16 units[2];
        const usize count = encode_utf16(decoded.code_point, Slice<char16>{units, 2});
        if (count == 0) {
            cursor += decoded.size;
            continue;
        }
        if (chunk_size + count > 512) {
            if (write_console(handle, chunk, chunk_size) != chunk_size) return flushed;
            flushed    = cursor;
            chunk_size = 0;
        }
        for (usize index = 0; index < count; index += 1) {
            chunk[chunk_size] = static_cast<wchar>(units[index]);
            chunk_size += 1;
        }
        cursor += decoded.size;
    }
    if (chunk_size > 0 && write_console(handle, chunk, chunk_size) != chunk_size) return flushed;
    return text.size;
}

usize write_wide(Standard_Stream stream, const wchar *data, usize size) noexcept {
    NOSTD_ASSERT(stream == STDOUT || stream == STDERR);
    if (data == nullptr || size == 0) [[unlikely]] {
        return 0;
    }

    const Handle handle = get_native_handle(stream);
    if (is_invalid_handle(handle)) [[unlikely]] {
        return 0;
    }

    Dword mode = 0;
    if (GetConsoleMode(handle, &mode) != 0) {
        return write_console(handle, data, size);
    }

    usize bytes = 0;
    if (!try_multiply(&bytes, size, sizeof(wchar))) [[unlikely]] {
        size  = USIZE_MAX / sizeof(wchar);
        bytes = size * sizeof(wchar);
    }
    return write_handle(handle, data, bytes) / sizeof(wchar);
}

usize read(Standard_Stream stream, void *data, usize bytes) noexcept {
    NOSTD_ASSERT(stream == STDIN);
    if (bytes == 0) [[unlikely]] {
        return 0;
    }
    NOSTD_ASSERT(data != nullptr);

    const Handle handle = get_native_handle(STDIN);
    if (is_invalid_handle(handle)) [[unlikely]] {
        return 0;
    }
    return read_handle(handle, data, bytes);
}

bool flush(Standard_Stream stream) noexcept {
    NOSTD_ASSERT(stream == STDOUT || stream == STDERR);

    const Handle handle = get_native_handle(stream);
    if (is_invalid_handle(handle)) [[unlikely]] {
        return false;
    }
    return GetFileType(handle) != windows::FILE_TYPE_UNKNOWN || GetLastError() == 0;
}

native::File_Handle get_native_handle(Standard_Stream stream) noexcept {
    Dword which = windows::STD_OUTPUT_HANDLE;
    switch (stream) {
        case STDIN:  which = windows::STD_INPUT_HANDLE; break;
        case STDOUT: which = windows::STD_OUTPUT_HANDLE; break;
        case STDERR: which = windows::STD_ERROR_HANDLE; break;
    }
    return GetStdHandle(which);
}

} // namespace nostd
