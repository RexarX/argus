#include <nostd/spin_lock.hpp>

#include "check.hpp"

using namespace nostd;

void test_spin_lock() {
    Spin_Lock spin{};
    CHECK(try_lock(&spin));
    CHECK(!try_lock(&spin));
    CHECK(!try_lock_for(&spin, milliseconds(1)));
    CHECK(!try_lock_until(&spin, now_monotonic() + milliseconds(1)));
    CHECK(try_unlock(&spin));
    CHECK(!try_unlock(&spin));

    lock(&spin);
    unlock(&spin);

    lock_for(&spin, seconds(1));
    unlock(&spin);

    lock_until(&spin, now_monotonic() + seconds(1));
    unlock(&spin);

    CHECK(try_lock_until(&spin, now_monotonic()));
    unlock(&spin);
    CHECK(try_lock_for(&spin, nanoseconds(0)));
    unlock(&spin);
}
