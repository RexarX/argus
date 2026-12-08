#include <nostd/linux.hpp>

#include "posix/filesystem.hpp"

#include <errno.h>
#include <fcntl.h>
#include <sys/random.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/types.h>
#include <unistd.h>

// glibc declares this only under _GNU_SOURCE. That macro is too late once another
// libc header has already been included, so declare it when the header did not.
#ifndef __USE_GNU
extern "C" ssize_t copy_file_range(
        int fd_in,
        off_t *off_in,
        int fd_out,
        off_t *off_out,
        size_t len,
        unsigned int flags);
#endif

#ifndef POSIX_FADV_SEQUENTIAL
#define POSIX_FADV_SEQUENTIAL 2
extern "C" int posix_fadvise(int fd, off_t offset, off_t length, int advice);
#endif

namespace nostd::linux_os {

bool rename_native_path(const char *from, const char *to) noexcept {
#ifdef SYS_renameat
    return ::syscall(SYS_renameat, AT_FDCWD, from, AT_FDCWD, to) == 0;
#else
    return ::syscall(SYS_renameat2, AT_FDCWD, from, AT_FDCWD, to, 0) == 0;
#endif
}

void advise_sequential(Descriptor fd) noexcept {
    ::posix_fadvise(fd, 0, 0, POSIX_FADV_SEQUENTIAL);
}

Copy_Status copy_contents(Descriptor from, Descriptor to) noexcept {
    while (true) {
        const auto copied = ::copy_file_range(from, nullptr, to, nullptr, 0x40000000u, 0);
        if (copied < 0) {
            if (errno == EINTR) continue;
            if (errno == ENOSYS || errno == EXDEV || errno == EINVAL || errno == EOPNOTSUPP) {
                return Copy_Status::FALLBACK;
            }
            return Copy_Status::FAILED;
        }
        if (copied == 0) return Copy_Status::DONE;
    }
}

System_Time get_modification_time(const struct stat &status) noexcept {
    return system_time_from_unix(static_cast<s64>(status.st_mtim.tv_sec), static_cast<s64>(status.st_mtim.tv_nsec));
}

bool fill_secure_random(void *data, usize size) noexcept {
    if (size == 0) return true;
    if (data == nullptr) [[unlikely]] {
        return false;
    }

    auto *bytes = static_cast<unsigned char *>(data);
    while (size > 0) {
        const ssize_t filled = ::getrandom(bytes, size, 0);
        if (filled < 0) {
            if (errno == EINTR) continue;
            return false;
        }
        bytes += filled;
        size -= static_cast<usize>(filled);
    }
    return true;
}

} // namespace nostd::linux_os
