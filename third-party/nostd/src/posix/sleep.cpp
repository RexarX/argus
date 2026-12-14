#include "sleep.hpp"

#include <nostd/time.hpp>
#include <nostd/panic.hpp>
#include <nostd/platform.hpp>
#include <nostd/types.hpp>

#include <errno.h>
#include <time.h>

namespace nostd::posix {

void sleep_span(Duration duration) noexcept {
    if (duration.nanoseconds <= 0) return;

    const s64 seconds = duration.nanoseconds / NANOSECONDS_PER_SECOND;
    struct timespec request = {};
    request.tv_sec = static_cast<time_t>(seconds);
    if (static_cast<s64>(request.tv_sec) != seconds) [[unlikely]] {
        NOSTD_PANIC("Sleep duration is out of range!");
        return;
    }
    request.tv_nsec = static_cast<long>(duration.nanoseconds % NANOSECONDS_PER_SECOND);

    struct timespec remain = {};
    while (true) {
#if NOSTD_OS_MACOS
        const int result = nanosleep(&request, &remain) == 0 ? 0 : errno;
#else
        const int result = clock_nanosleep(CLOCK_MONOTONIC, 0, &request, &remain);
#endif
        if (result == 0) return;
        if (result != EINTR) [[unlikely]] {
            NOSTD_PANIC("Sleep failed!");
            return;
        }
        request = remain;
    }
}

} // namespace nostd::posix
