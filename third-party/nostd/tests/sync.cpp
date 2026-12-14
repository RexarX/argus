#include <nostd/sync.hpp>

#include <nostd/atomic.hpp>
#include <nostd/platform.hpp>
#include <nostd/thread.hpp>
#include <nostd/types.hpp>

#include "check.hpp"

#include <stdlib.h>

using namespace nostd;

namespace {

void start_thread(Thread *thread, Thread_Proc proc, void *data) {
    if (!init(thread, proc, data)) ::abort();
}

struct Mutex_Test {
    Mutex mutex;
    Semaphore ready;
    bool excluded   = false;
    bool entered    = false;
};

void test_mutex_worker(void *data) noexcept {
    auto *test = static_cast<Mutex_Test *>(data);
    const bool acquired = try_lock(&test->mutex);
    if (acquired) unlock(&test->mutex);
    test->excluded = !acquired;
    signal(&test->ready);
    lock(&test->mutex);
    test->entered = true;
    unlock(&test->mutex);
}

struct Read_Write_Test {
    Read_Write_Mutex mutex;
    Semaphore ready;
    Semaphore release;
    bool shared = false;
};

void test_read_write_worker(void *data) noexcept {
    auto *test = static_cast<Read_Write_Test *>(data);
    test->shared = try_lock_read(&test->mutex);
    signal(&test->ready);
    wait(&test->release);
    if (test->shared) unlock_read(&test->mutex);

    lock_write(&test->mutex);
    signal(&test->ready);
    wait(&test->release);
    unlock_write(&test->mutex);
}

struct Condition_Test {
    Mutex mutex;
    Condition_Variable condition;
    Semaphore ready;
    Semaphore done;
    u32 tickets  = 0;
    u32 consumed = 0;
    bool stop    = false;
};

void test_condition_worker(void *data) noexcept {
    auto *test = static_cast<Condition_Test *>(data);
    lock(&test->mutex);
    signal(&test->ready);
    while (test->tickets == 0 && !test->stop) {
        wait(&test->condition, &test->mutex);
    }
    if (test->tickets != 0) {
        test->tickets -= 1;
        test->consumed += 1;
    }
    unlock(&test->mutex);
    signal(&test->done);
}

constexpr u32 PARTICIPANTS = 3;
constexpr u32 ROUNDS       = 128;

struct Barrier_Test {
    Barrier barrier;
    u32 slots[PARTICIPANTS] = {};
    u32 leaders[ROUNDS * 2] = {};
};

struct Participant {
    Barrier_Test *test = nullptr;
    u32 index          = 0;
    bool observed_all  = false;
};

void test_barrier_worker(void *data) noexcept {
    auto *participant = static_cast<Participant *>(data);
    auto *test        = participant->test;
    bool observed_all = true;
    for (u32 round = 0; round < ROUNDS; round += 1) {
        test->slots[participant->index] = round + 1;
        if (wait(&test->barrier)) atomic_add(&test->leaders[round * 2], 1u, Memory_Order::RELAXED);
        for (u32 index = 0; index < PARTICIPANTS; index += 1) {
            observed_all = observed_all && test->slots[index] == round + 1;
        }
        if (wait(&test->barrier)) atomic_add(&test->leaders[round * 2 + 1], 1u, Memory_Order::RELAXED);
    }
    participant->observed_all = observed_all;
}

} // namespace

void test_sync() {
    Thread worker;
    Mutex_Test mutex_test;
    init(&mutex_test.mutex);
    init(&mutex_test.ready, 2);
    CHECK(get_native_handle(&mutex_test.mutex) != nullptr);
    CHECK(get_native_handle(&mutex_test.ready) != Native_Semaphore_Handle{});
    CHECK(try_wait(&mutex_test.ready));
    CHECK(try_wait(&mutex_test.ready));
    CHECK(!try_wait(&mutex_test.ready));
    lock(&mutex_test.mutex);
    start_thread(&worker, test_mutex_worker, &mutex_test);
    wait(&mutex_test.ready);
    CHECK(mutex_test.excluded);
    unlock(&mutex_test.mutex);
    join(&worker);
    CHECK(mutex_test.entered);
    CHECK(try_lock(&mutex_test.mutex));
    unlock(&mutex_test.mutex);
    destroy(&mutex_test.ready);
    destroy(&mutex_test.mutex);

    Read_Write_Test read_write;
    init(&read_write.mutex);
    init(&read_write.ready);
    init(&read_write.release);
    CHECK(get_native_handle(&read_write.mutex) != nullptr);
    lock_read(&read_write.mutex);
    start_thread(&worker, test_read_write_worker, &read_write);
    wait(&read_write.ready);
    CHECK(read_write.shared);
    unlock_read(&read_write.mutex);
    const bool writer_entered = try_lock_write(&read_write.mutex);
    CHECK(!writer_entered);
    if (writer_entered) unlock_write(&read_write.mutex);
    signal(&read_write.release);
    wait(&read_write.ready);
    const bool reader_entered = try_lock_read(&read_write.mutex);
    CHECK(!reader_entered);
    if (reader_entered) unlock_read(&read_write.mutex);
    signal(&read_write.release);
    join(&worker);
    CHECK(try_lock_write(&read_write.mutex));
    unlock_write(&read_write.mutex);
    destroy(&read_write.release);
    destroy(&read_write.ready);
    destroy(&read_write.mutex);

    Thread workers[PARTICIPANTS] = {};
    Condition_Test condition;
    init(&condition.mutex);
    init(&condition.condition);
    init(&condition.ready);
    init(&condition.done);
    CHECK(get_native_handle(&condition.condition) != nullptr);
    for (auto &entry : workers) {
        start_thread(&entry, test_condition_worker, &condition);
    }
    for (u32 index = 0; index < PARTICIPANTS; index += 1) {
        wait(&condition.ready);
    }
    lock(&condition.mutex);
    condition.tickets = 1;
    wake_one(&condition.condition);
    unlock(&condition.mutex);
    wait(&condition.done);
    CHECK(!try_wait(&condition.done));
    lock(&condition.mutex);
    CHECK(condition.consumed == 1);
    condition.stop = true;
    wake_all(&condition.condition);
    unlock(&condition.mutex);
    for (auto &entry : workers) {
        join(&entry);
    }
    CHECK(try_wait(&condition.done));
    CHECK(try_wait(&condition.done));
    CHECK(!try_wait(&condition.done));
    destroy(&condition.done);
    destroy(&condition.ready);
    destroy(&condition.condition);
    destroy(&condition.mutex);

    Barrier_Test barrier;
    init(&barrier.barrier, 1);
    CHECK(wait(&barrier.barrier));
    destroy(&barrier.barrier);
    init(&barrier.barrier, PARTICIPANTS);
#if !NOSTD_OS_MACOS
    CHECK(get_native_handle(&barrier.barrier) != nullptr);
#endif
    Participant participants[PARTICIPANTS] = {};
    for (u32 index = 0; index < PARTICIPANTS; index += 1) {
        participants[index] = {.test = &barrier, .index = index};
        start_thread(&workers[index], test_barrier_worker, &participants[index]);
    }
    for (u32 index = 0; index < PARTICIPANTS; index += 1) {
        join(&workers[index]);
        CHECK(participants[index].observed_all);
    }
    for (u32 leaders : barrier.leaders) {
        CHECK(leaders == 1);
    }
    destroy(&barrier.barrier);
}
