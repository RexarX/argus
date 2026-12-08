#include "sleep.hpp"

#include <nostd/panic.hpp>
#include <nostd/types.hpp>

#include "../windows_api.hpp"

namespace nostd::windows {

namespace {

constexpr Dword HIGH_RESOLUTION_TIMER = 0x00000002u;
constexpr Dword TIMER_ALL_ACCESS      = 0x001F0003u;
constexpr Dword WAIT_FOREVER          = 0xFFFFFFFFu;
constexpr s64 MAX_SLEEP_MILLISECONDS  = 0xFFFFFFFEll;

[[nodiscard]] void *high_resolution_timer() noexcept {
    struct Timer {
        void *handle = nullptr;
        bool failed  = false;
    };
    // One timer per thread. SetWaitableTimer is not safe to share across threads.
    thread_local Timer timer{};
    if (timer.handle != nullptr || timer.failed) return timer.handle;

    timer.handle = CreateWaitableTimerExW(nullptr, nullptr, HIGH_RESOLUTION_TIMER, TIMER_ALL_ACCESS);
    timer.failed = timer.handle == nullptr;
    return timer.handle;
}

void sleep_milliseconds(s64 milliseconds) noexcept {
    while (milliseconds > 0) {
        const Dword chunk = milliseconds > MAX_SLEEP_MILLISECONDS
                ? static_cast<Dword>(MAX_SLEEP_MILLISECONDS)
                : static_cast<Dword>(milliseconds);
        Sleep(chunk);
        milliseconds -= chunk;
    }
}

} // namespace

void sleep_span(Duration duration) noexcept {
    if (duration.nanoseconds <= 0) return;

    void *timer = high_resolution_timer();
    if (timer != nullptr) {
        s64 ticks = duration.nanoseconds / 100;
        if (duration.nanoseconds % 100 != 0) ticks += 1;
        Large_Integer due{};
        due.value = -ticks;
        if (SetWaitableTimer(timer, &due, 0, nullptr, nullptr, 0) == 0) [[unlikely]] {
            NOSTD_PANIC("Sleep failed!");
        }
        if (WaitForSingleObject(timer, WAIT_FOREVER) != 0) [[unlikely]] {
            NOSTD_PANIC("Sleep failed!");
        }
        return;
    }

    s64 milliseconds = duration.nanoseconds / NANOSECONDS_PER_MILLISECOND;
    if (duration.nanoseconds % NANOSECONDS_PER_MILLISECOND != 0) {
        if (milliseconds == S64_MAX) [[unlikely]] {
            NOSTD_PANIC("Sleep failed!");
        }
        milliseconds += 1;
    }
    sleep_milliseconds(milliseconds);
}

} // namespace nostd::windows
