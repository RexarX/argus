#include <nostd/mem/temporary_storage.hpp>
#include <nostd/native.hpp>

#include "check.hpp"

#if NOSTD_OS_POSIX
#include <sys/stat.h>
#endif

using namespace nostd;

void test_posix() {
#if NOSTD_OS_POSIX
    NOSTD_TEMPORARY_SCOPE();

    const native::Native_Path path = native::to_native_path("abc");
    CHECK(path.size == 3);
    CHECK(path.data[0] == 'a');
    CHECK(path.data[1] == 'b');
    CHECK(path.data[2] == 'c');
    CHECK(path.data[3] == 0);

    CHECK(native::to_stored_handle(4) == 5);
    CHECK(native::to_file_handle(5) == 4);

    struct stat status{};
#if NOSTD_OS_LINUX
    status.st_mtim.tv_sec  = 1500000000;
    status.st_mtim.tv_nsec = 250;
#elif NOSTD_OS_MACOS
    status.st_mtimespec.tv_sec  = 1500000000;
    status.st_mtimespec.tv_nsec = 250;
#endif
    const System_Time modification = native::get_modification_time(status);
    CHECK(modification.nanoseconds == 1500000000ll * 1000000000ll + 250);
    CHECK(modification.nanoseconds > 946684800ll * 1000000000ll);
#endif
}
