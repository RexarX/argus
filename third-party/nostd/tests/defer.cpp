#include <nostd/defer.hpp>

#include "check.hpp"

void test_defer() {
    int value = 1;
    {
        defer { value *= 2; };
        defer { value += 3; };
        CHECK(value == 1);
    }
    CHECK(value == 8);
}
