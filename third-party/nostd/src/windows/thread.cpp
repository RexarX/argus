#include <nostd/thread.hpp>

#include <nostd/assert.hpp>
#include <nostd/mem/temporary_storage.hpp>
#include <nostd/panic.hpp>

#include "../windows_api.hpp"

#include <process.h>

namespace nostd {

namespace {

unsigned __stdcall run_thread(void *data) noexcept {
    const auto *thread = static_cast<const Thread *>(data);
    if (thread->initialize_storage) init_temporary_storage();
    thread->proc(thread->data);
    if (has_temporary_storage()) destroy_temporary_storage();
    return 0;
}

} // namespace

bool init(Thread *thread, Thread_Proc proc, void *data, bool init_temporary_storage) noexcept {
    NOSTD_ASSERT(thread != nullptr && !is_joinable(*thread));
    NOSTD_ASSERT(proc != nullptr);

    thread->proc               = proc;
    thread->data               = data;
    thread->initialize_storage = init_temporary_storage;
    thread->handle             = reinterpret_cast<Native_Thread_Handle>(
            ::_beginthreadex(nullptr, 0, run_thread, thread, 0, nullptr));
    if (thread->handle == nullptr) [[unlikely]] {
        *thread = {};
        return false;
    }
    return true;
}

void join(Thread *thread) noexcept {
    NOSTD_ASSERT(thread != nullptr && is_joinable(*thread));

    const windows::Dword status = ::WaitForSingleObject(thread->handle, 0);
    if (status == windows::WAIT_TIMED_OUT) {
        if (::GetThreadId(thread->handle) == ::GetCurrentThreadId()) [[unlikely]] {
            NOSTD_ASSERT(false, "Cannot join the calling thread!");
            NOSTD_PANIC("Cannot join the calling thread!");
            return;
        }
        if (::WaitForSingleObject(thread->handle, windows::WAIT_FOREVER) != windows::WAIT_SIGNALED) [[unlikely]] {
            NOSTD_PANIC("Failed to join thread!");
            return;
        }
    } else if (status != windows::WAIT_SIGNALED) [[unlikely]] {
        NOSTD_PANIC("Failed to join thread!");
        return;
    }
    if (!::CloseHandle(thread->handle)) [[unlikely]] {
        NOSTD_PANIC("Failed to close thread handle!");
        return;
    }
    *thread = {};
}

Native_Thread_Handle get_native_handle(const Thread &thread) noexcept {
    NOSTD_ASSERT(is_joinable(thread));
    return thread.handle;
}

void yield_thread() noexcept {
    ::SwitchToThread();
}

Thread_Id get_thread_id() noexcept { return
    ::GetCurrentThreadId();
}

u32 get_core_count() noexcept {
    constexpr u16 ALL_GROUPS = U16_MAX;
    const auto count = ::GetActiveProcessorCount(ALL_GROUPS);
    if (count == 0) [[unlikely]] {
        NOSTD_PANIC("Failed to get core count!");
    }
    return static_cast<u32>(count);
}

} // namespace nostd
