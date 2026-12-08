#include <nostd/mem/temporary_storage.hpp>

#include <nostd/mem/allocator.hpp>
#include <nostd/mem/arena.hpp>
#include <nostd/types.hpp>

#include "../check.hpp"

using namespace nostd;

void test_temporary_storage() {
    CHECK(!has_temporary_storage());
    CHECK(has_caps(get_temporary_allocator(), Allocator_Caps::FREE_ALL));
    CHECK(has_caps(get_temporary_allocator(), Allocator_Caps::RESIZE_IN_PLACE));
    CHECK(has_caps(get_temporary_allocator(), Allocator_Caps::MULTIPLE_THREADS));
    CHECK(!has_temporary_storage());

    Arena_Options options{};
    options.initial_capacity = 256;
    options.max_capacity     = 256;
    options.growth           = Arena_Growth::FIXED;
    init_temporary_storage(options);
    CHECK(has_temporary_storage());
    CHECK(get_temporary_storage() != nullptr);

    void *first = allocate_temporary(32);
    CHECK(first != nullptr);
    static_cast<u8 *>(first)[0] = 3;
    void *grown = resize(get_temporary_allocator(), first, 32, 48);
    CHECK(grown == first);
    CHECK(static_cast<u8 *>(grown)[0] == 3);

    const usize used = get_used_bytes(*get_temporary_storage());
    {
        NOSTD_TEMPORARY_SCOPE();
        void *scratch = allocate_temporary(64);
        CHECK(scratch != nullptr);
        CHECK(get_used_bytes(*get_temporary_storage()) > used);
    }
    CHECK(get_used_bytes(*get_temporary_storage()) == used);
    CHECK(allocate_temporary(256) == nullptr);

    {
        NOSTD_PUSH_ALLOCATOR(get_temporary_allocator());
        void *from_current = allocate(16);
        CHECK(from_current != nullptr);
    }

    reset_temporary_storage();
    CHECK(get_used_bytes(*get_temporary_storage()) == 0);
    CHECK(allocate_temporary(16) != nullptr);
    destroy_temporary_storage();
    CHECK(!has_temporary_storage());
    CHECK(get_temporary_storage() == nullptr);

    void *lazy = allocate_temporary(8);
    CHECK(lazy != nullptr);
    CHECK(has_temporary_storage());
    destroy_temporary_storage();
    CHECK(!has_temporary_storage());
    reset_allocator();
}
