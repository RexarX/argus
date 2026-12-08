#include <nostd/macos.hpp>

#include "posix/filesystem.hpp"

#include <copyfile.h>
#include <fcntl.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <sys/stdio.h>

namespace nostd::macos {

bool rename_native_path(const char *from, const char *to) noexcept {
    return ::renameat(AT_FDCWD, from, AT_FDCWD, to) == 0;
}

void advise_sequential(Descriptor fd) noexcept {
    ::fcntl(fd, F_RDAHEAD, 1);
}

Copy_Status copy_contents(Descriptor from, Descriptor to) noexcept {
    if (::fcopyfile(from, to, nullptr, COPYFILE_ALL) == 0) return Copy_Status::DONE;
    return Copy_Status::FALLBACK;
}

System_Time get_modification_time(const struct stat &status) noexcept {
    return system_time_from_unix(
            static_cast<s64>(status.st_mtimespec.tv_sec),
            static_cast<s64>(status.st_mtimespec.tv_nsec));
}

bool fill_secure_random(void *data, usize size) noexcept {
    if (size == 0) return true;
    if (data == nullptr) [[unlikely]] {
        return false;
    }
    arc4random_buf(data, size);
    return true;
}

} // namespace nostd::macos
