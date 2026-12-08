#include <nostd/io.hpp>

#include <nostd/assert.hpp>
#include <nostd/checked.hpp>
#include <nostd/detail/string_view_type.hpp>
#include <nostd/native.hpp>
#include <nostd/types.hpp>

#include <errno.h>
#include <fcntl.h>
#include <unistd.h>

namespace nostd {

namespace {

[[nodiscard]] usize write_fd(int fd, const void *data, usize bytes) noexcept {
    const char *pointer = static_cast<const char *>(data);
    usize remaining     = bytes;
    usize total         = 0;
    while (remaining > 0) {
        const usize chunk  = remaining > 0x40000000u ? 0x40000000u : remaining;
        const auto written = ::write(fd, pointer, chunk);
        if (written > 0) [[likely]] {
            pointer += written;
            remaining -= static_cast<usize>(written);
            total += static_cast<usize>(written);
            continue;
        }
        if (written < 0 && errno == EINTR) continue;
        break;
    }
    return total;
}

[[nodiscard]] usize read_fd(int fd, void *data, usize bytes) noexcept {
    char *pointer   = static_cast<char *>(data);
    usize remaining = bytes;
    usize total     = 0;
    while (remaining > 0) {
        const usize chunk = remaining > 0x40000000u ? 0x40000000u : remaining;
        const auto got    = ::read(fd, pointer, chunk);
        if (got > 0) [[likely]] {
            pointer += got;
            remaining -= static_cast<usize>(got);
            total += static_cast<usize>(got);
            if (static_cast<usize>(got) < chunk) [[unlikely]] {
                break;
            }
            continue;
        }
        if (got < 0 && errno == EINTR) continue;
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

    const int fd = get_native_handle(stream);
    if (fd < 0) [[unlikely]] {
        return 0;
    }
    return write_fd(fd, data, bytes);
}

usize write(Standard_Stream stream, String_View text) noexcept {
    return write(stream, text.data, is_empty(text) ? 0 : text.size);
}

usize write_wide(Standard_Stream stream, const wchar *data, usize size) noexcept {
    NOSTD_ASSERT(stream == STDOUT || stream == STDERR);
    if (data == nullptr || size == 0) [[unlikely]] {
        return 0;
    }

    usize bytes = 0;
    if (!try_multiply(&bytes, size, sizeof(wchar))) [[unlikely]] {
        size  = USIZE_MAX / sizeof(wchar);
        bytes = size * sizeof(wchar);
    }
    return write(stream, data, bytes) / sizeof(wchar);
}

usize read(Standard_Stream stream, void *data, usize bytes) noexcept {
    NOSTD_ASSERT(stream == STDIN);
    if (bytes == 0) [[unlikely]] {
        return 0;
    }
    NOSTD_ASSERT(data != nullptr);
    return read_fd(STDIN_FILENO, data, bytes);
}

bool flush(Standard_Stream stream) noexcept {
    NOSTD_ASSERT(stream == STDOUT || stream == STDERR);
    return ::fcntl(get_native_handle(stream), F_GETFD) != -1;
}

native::File_Handle get_native_handle(Standard_Stream stream) noexcept {
    switch (stream) {
        case STDIN:  return STDIN_FILENO;
        case STDOUT: return STDOUT_FILENO;
        case STDERR: return STDERR_FILENO;
    }
    return -1;
}

} // namespace nostd
