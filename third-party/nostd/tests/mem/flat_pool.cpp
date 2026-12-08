#include <nostd/mem/common.hpp>
#include <nostd/mem/flat_pool.hpp>

#include "../check.hpp"

using namespace nostd;

void test_flat_pool() {
    Flat_Pool pool{};
    Flat_Pool_Options options{};
    options.reserve          = 1024 * 1024;
    options.poison_on_reset  = true;
    options.decommit_on_reset = false;
    init(&pool, options);

    auto *bytes = static_cast<u8 *>(allocate(&pool, 32));
    CHECK(bytes != nullptr);
    CHECK(is_aligned(bytes, DEFAULT_ALIGNMENT));
    bytes[0] = 9;
    const Flat_Pool_Mark mark = get_mark(pool);
    auto *second = static_cast<u8 *>(allocate(&pool, 16));
    CHECK(second != nullptr);
    CHECK(second > bytes);
    CHECK(get_used_bytes(pool) >= 48);
    CHECK(get_committed_bytes(pool) >= get_used_bytes(pool));

    rewind(&pool, mark);
    CHECK(get_used_bytes(pool) == static_cast<usize>(mark.ptr - pool.base));
    CHECK(second[0] == POISON_FILL);

    reset(&pool);
    auto *again = static_cast<u8 *>(allocate(&pool, 8));
    CHECK(again != nullptr);
    CHECK(again[0] == POISON_FILL);

    Allocator allocator = to_allocator(&pool);
    CHECK(has_caps(allocator, Allocator_Caps::FREE_ALL));
    CHECK(has_caps(allocator, Allocator_Caps::RESIZE_IN_PLACE));
    reset(&pool);
    void *block = allocate(allocator, 64);
    CHECK(block != nullptr);
    void *grown = resize(allocator, block, 64, 128);
    CHECK(grown == block);
    free_all(allocator);
    CHECK(get_used_bytes(pool) == 0);

    {
        NOSTD_FLAT_POOL_SCOPE(&pool);
        CHECK(allocate(&pool, 4) != nullptr);
    }
    CHECK(get_used_bytes(pool) == 0);

    destroy(&pool);
}
