#include <nostd/mem/arena.hpp>

#include <nostd/mem/allocator.hpp>
#include <nostd/mem/common.hpp>
#include <nostd/types.hpp>

#include "../check.hpp"

using namespace nostd;

void test_arena() {
    Arena arena{};
    Arena_Options options{};
    options.initial_capacity = 128;
    options.max_capacity     = 64 * 1024;
    options.growth           = Arena_Growth::GEOMETRIC;
    options.poison_on_reset  = true;
    init(&arena, options);

    auto *bytes = static_cast<u8 *>(allocate(&arena, 16));
    CHECK(bytes != nullptr);
    CHECK(is_aligned(bytes, DEFAULT_ALIGNMENT));
    bytes[0] = 7;
    const usize used_before_reset = get_used_bytes(arena);
    CHECK(used_before_reset >= 16);
    reset(&arena);
    auto *again = static_cast<u8 *>(allocate(&arena, 16));
    CHECK(again != nullptr);
    CHECK(again[0] == POISON_FILL);
    CHECK(get_used_bytes(arena) >= 16);

    Allocator allocator = to_allocator(&arena);
    CHECK(has_caps(allocator, Allocator_Caps::FREE_ALL));
    CHECK(has_caps(allocator, Allocator_Caps::RESIZE_IN_PLACE));
    CHECK(!has_caps(allocator, Allocator_Caps::FREE));
    CHECK(!has_caps(allocator, Allocator_Caps::MULTIPLE_THREADS));

    reset(&arena);
    void *first = allocate(allocator, 32);
    CHECK(first != nullptr);
    static_cast<u8 *>(first)[0] = 11;
    void *grown = resize(allocator, first, 32, 48);
    CHECK(grown == first);
    CHECK(static_cast<u8 *>(grown)[0] == 11);
    void *second = allocate(allocator, 32);
    CHECK(second != nullptr);
    void *moved = resize(allocator, first, 48, 64);
    CHECK(moved != nullptr);
    CHECK(moved != first);
    CHECK(static_cast<u8 *>(moved)[0] == 11);
    (void)second;

    free_all(allocator);
    CHECK(get_used_bytes(arena) == 0);

    void *kept     = allocate(&arena, 16);
    const usize kept_used = get_used_bytes(arena);
    CHECK(kept != nullptr);
    {
        NOSTD_ARENA_SCOPE(&arena);
        void *temporary = allocate(&arena, 64);
        CHECK(temporary != nullptr);
        CHECK(get_used_bytes(arena) > kept_used);
    }
    CHECK(get_used_bytes(arena) == kept_used);
    destroy(&arena);

    Arena growing{};
    Arena_Options growing_options = options;
    growing_options.initial_capacity = 128;
    init(&growing, growing_options);
    CHECK(allocate(&growing, 200) != nullptr);
    CHECK(get_stats(growing).block_count >= 2);
    reset(&growing);
    CHECK(get_stats(growing).block_count == 1);
    CHECK(get_stats(growing).capacity >= 200);
    CHECK(get_used_bytes(growing) == 0);
    destroy(&growing);

    Arena fixed{};
    Arena_Options fixed_options{};
    fixed_options.initial_capacity = 64;
    fixed_options.max_capacity     = 64;
    fixed_options.growth           = Arena_Growth::FIXED;
    init(&fixed, fixed_options);
    CHECK(allocate(&fixed, 64) != nullptr);
    CHECK(allocate(&fixed, 1) == nullptr);
    destroy(&fixed);

    Arena outer{};
    init(&outer, options);
    Arena inner{};
    Arena_Options inner_options{};
    inner_options.initial_capacity = 64;
    inner_options.max_capacity     = 64;
    inner_options.growth           = Arena_Growth::FIXED;
    inner_options.backing          = to_allocator(&outer);
    init(&inner, inner_options);
    CHECK(allocate(&inner, 32) != nullptr);
    const usize outer_used = get_used_bytes(outer);
    CHECK(outer_used > 0);
    destroy(&inner);
    CHECK(get_used_bytes(outer) == outer_used);
    destroy(&outer);
}
