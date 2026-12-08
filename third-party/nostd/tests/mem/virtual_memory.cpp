#include <nostd/mem/common.hpp>
#include <nostd/mem/virtual_memory.hpp>

#include "../check.hpp"

using namespace nostd;

void test_virtual_memory() {
    const usize page = get_page_size();
    CHECK(page >= 4096);
    CHECK(is_power_of_two(page));

    const usize bytes = page * 4;
    void *reserved     = reserve_virtual_memory(bytes);
    CHECK(reserved != nullptr);
    CHECK(is_aligned(reserved, page));
    CHECK(commit_virtual_memory(reserved, page));

    auto *data = static_cast<u8 *>(reserved);
    data[0]    = 42;
    data[page - 1] = 7;
    CHECK(data[0] == 42);

    decommit_virtual_memory(reserved, page);
    CHECK(commit_virtual_memory(reserved, page));
    release_virtual_memory(reserved, bytes);
    CHECK(reserve_virtual_memory(0) == nullptr);
}
