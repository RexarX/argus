#include <nostd/thread.hpp>

#include <nostd/assert.hpp>
#include <nostd/mem/temporary_storage.hpp>
#include <nostd/panic.hpp>
#include <nostd/platform.hpp>

#include <pthread.h>
#include <sched.h>
#include <unistd.h>
#if NOSTD_OS_LINUX
#include <sys/syscall.h>
#else
#include <stdint.h>
#endif

namespace nostd {

u32 get_core_count() noexcept {
    const long count = ::sysconf(_SC_NPROCESSORS_ONLN);
    if (count <= 0 || static_cast<u64>(count) > U32_MAX) [[unlikely]] {
        NOSTD_PANIC("Failed to get core count!");
        return 0;
    }
    return static_cast<u32>(count);
}

namespace {

void *run_thread(void *data) noexcept {
    const auto *thread = static_cast<const Thread *>(data);
    if (thread->initialize_storage) init_temporary_storage();
    thread->proc(thread->data);
    if (has_temporary_storage()) destroy_temporary_storage();
    return nullptr;
}

} // namespace

bool init(Thread *thread, Thread_Proc proc, void *data, bool init_temporary_storage) noexcept {
    NOSTD_ASSERT(thread != nullptr && !is_joinable(*thread));
    NOSTD_ASSERT(proc != nullptr);

    thread->proc               = proc;
    thread->data               = data;
    thread->initialize_storage = init_temporary_storage;
    if (::pthread_create(&thread->handle, nullptr, run_thread, thread) != 0) [[unlikely]] {
        *thread = {};
        return false;
    }
    return true;
}

void join(Thread *thread) noexcept {
    NOSTD_ASSERT(thread != nullptr && is_joinable(*thread));
    if (::pthread_equal(thread->handle, ::pthread_self())) [[unlikely]] {
        NOSTD_ASSERT(false, "Cannot join the calling thread!");
        NOSTD_PANIC("Cannot join the calling thread!");
        return;
    }
    if (::pthread_join(thread->handle, nullptr) != 0) [[unlikely]] {
        NOSTD_PANIC("Failed to join thread!");
        return;
    }

    *thread = {};
}

Native_Thread_Handle get_native_handle(const Thread &thread) noexcept {
    NOSTD_ASSERT(is_joinable(thread));
    return thread.handle;
}

void yield_thread() noexcept {
    ::sched_yield();
}

Thread_Id get_thread_id() noexcept {
#if NOSTD_OS_LINUX
    // The libc syscall wrapper also supports systems predating glibc's gettid.
    const long id = ::syscall(SYS_gettid);
    if (id <= 0) [[unlikely]] {
        NOSTD_PANIC("Failed to get thread ID!");
    }
#else
    uint64_t id = 0;
    if (::pthread_threadid_np(nullptr, &id) != 0) [[unlikely]] {
        NOSTD_PANIC("Failed to get thread ID!");
    }
#endif
    return static_cast<Thread_Id>(id);
}

} // namespace nostd
