#include <nostd/thread.hpp>

#include <nostd/mem/temporary_storage.hpp>
#include <nostd/platform.hpp>
#include <nostd/sync.hpp>

#include "check.hpp"

#if NOSTD_OS_WINDOWS
#ifdef _WINDOWS_
#error nostd threading headers must not include the Windows SDK
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <stddef.h>
#else
#include <pthread.h>
#endif

using namespace nostd;

namespace {

#if NOSTD_OS_WINDOWS
static_assert(sizeof(windows::Mutex_Storage) == sizeof(SRWLOCK));
static_assert(alignof(windows::Mutex_Storage) == alignof(SRWLOCK));
static_assert(sizeof(windows::Condition_Variable_Storage) == sizeof(CONDITION_VARIABLE));
static_assert(alignof(windows::Condition_Variable_Storage) == alignof(CONDITION_VARIABLE));
static_assert(sizeof(windows::Barrier_Storage) == sizeof(SYNCHRONIZATION_BARRIER));
static_assert(alignof(windows::Barrier_Storage) == alignof(SYNCHRONIZATION_BARRIER));
static_assert(offsetof(windows::Barrier_Storage, reserved3) == offsetof(SYNCHRONIZATION_BARRIER, Reserved3));
static_assert(offsetof(windows::Barrier_Storage, reserved5) == offsetof(SYNCHRONIZATION_BARRIER, Reserved5));
#endif

thread_local int g_thread_value = 0;

struct Thread_Test {
    Semaphore ready;
    Semaphore release;
    Thread_Id id                = 0;
    int starting_value          = -1;
    bool started_with_storage   = false;
    bool used_temporary_storage = false;
#if NOSTD_OS_POSIX
    pthread_t self              = {};
#endif
};

void run_thread_test(void *data) noexcept {
    auto *test                   = static_cast<Thread_Test *>(data);
    test->id                     = get_thread_id();
    test->starting_value         = g_thread_value;
    g_thread_value               = 7;
    test->started_with_storage   = has_temporary_storage();
    test->used_temporary_storage = allocate_temporary(8) != nullptr && has_temporary_storage();
#if NOSTD_OS_POSIX
    test->self                   = ::pthread_self();
#endif
    yield_thread();
    signal(&test->ready);
    wait(&test->release);
}

} // namespace

void test_thread() {
    CHECK(get_core_count() > 0);
    Thread thread;
    Thread_Test test;
    const Thread_Id main_id = get_thread_id();
    g_thread_value = 19;
    init(&test.ready);
    init(&test.release);
    CHECK(main_id != 0);
    CHECK(!is_joinable(thread));

    for (int attempt = 0; attempt < 2; attempt += 1) {
        const bool started = attempt == 0 ? init(&thread, run_thread_test, &test)
                                          : init(&thread, run_thread_test, &test, false);
        CHECK(started);
        if (!started) break;
        wait(&test.ready);
        CHECK(is_joinable(thread));
        CHECK(test.id != 0 && test.id != main_id);
#if NOSTD_OS_WINDOWS
        CHECK(::GetThreadId(get_native_handle(thread)) == test.id);
#else
        CHECK(::pthread_equal(get_native_handle(thread), test.self));
#endif
        signal(&test.release);
        join(&thread);
        CHECK(!is_joinable(thread));
        CHECK(test.starting_value == 0);
        CHECK(test.started_with_storage == (attempt == 0));
        CHECK(test.used_temporary_storage);
        CHECK(g_thread_value == 19);
    }

    destroy(&test.release);
    destroy(&test.ready);
}
