#include <nostd/mem/bump.hpp>

#include <nostd/mem/allocator.hpp>
#include <nostd/mem/common.hpp>
#include <nostd/types.hpp>

#include "../check.hpp"

using namespace nostd;

void test_bump() {
    alignas(32) u8 storage[128];
    Bump bump{};
    init(&bump, storage, sizeof(storage));

    void *aligned = allocate(&bump, 16, 32);
    CHECK(aligned != nullptr);
    CHECK(is_aligned(aligned, 32));
    CHECK(aligned >= storage && aligned < storage + sizeof(storage));

    const Bump_Mark mark = get_mark(bump);
    void *second         = allocate(&bump, 16);
    CHECK(second != nullptr);
    CHECK(get_used_bytes(bump) > mark.offset);
    rewind(&bump, mark);
    CHECK(get_used_bytes(bump) == mark.offset);

    Allocator allocator = to_allocator(&bump);
    CHECK(has_caps(allocator, Allocator_Caps::FREE_ALL));
    CHECK(has_caps(allocator, Allocator_Caps::RESIZE_IN_PLACE));
    CHECK(!has_caps(allocator, Allocator_Caps::MULTIPLE_THREADS));

    void *tail = allocate(allocator, 24);
    CHECK(tail != nullptr);
    static_cast<u8 *>(tail)[0] = 5;
    void *grown = resize(allocator, tail, 24, 40);
    CHECK(grown == tail);
    CHECK(static_cast<u8 *>(grown)[0] == 5);
    void *after = allocate(allocator, 8);
    CHECK(after != nullptr);
    void *moved = resize(allocator, tail, 40, 48);
    CHECK(moved != nullptr);
    CHECK(moved != tail);
    CHECK(static_cast<u8 *>(moved)[0] == 5);
    (void)after;

    free_all(allocator);
    CHECK(get_used_bytes(bump) == 0);
    CHECK(allocate(&bump, sizeof(storage) + 1) == nullptr);
    CHECK(allocate(&bump, sizeof(storage)) != nullptr);
    CHECK(allocate(&bump, 1) == nullptr);
    reset(&bump);
    CHECK(get_used_bytes(bump) == 0);
    CHECK(allocate(&bump, 8) != nullptr);
}
