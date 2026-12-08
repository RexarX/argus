#include <nostd/binary_tree.hpp>
#include <nostd/format.hpp>
#include <nostd/hash.hpp>
#include <nostd/mem/arena.hpp>
#include <nostd/mem/temporary_storage.hpp>
#include <nostd/string_view.hpp>

#include "check.hpp"

using namespace nostd;

namespace {

struct Pair {
    s32 key = 0;
    s32 tag = 0;
};

[[nodiscard]] constexpr bool pair_key_less(const Pair &left, const Pair &right) noexcept {
    return left.key < right.key;
}

[[nodiscard]] constexpr bool descending(const int &left, const int &right) noexcept {
    return right < left;
}

constexpr int comptime_binary_tree() noexcept {
    Binary_Tree<int> values{};
    for (int item = 1; item <= 7; item += 1) {
        const Binary_Tree_Insert result = insert(&values, item);
        if (!result.inserted || !is_valid(values)) return 0;
    }
    if (min(values) != 1 || max(values) != 7) return 0;
    if (min(values) != *get_value(values, get_first(values))) return 0;
    if (max(values) != *get_value(values, get_last(values))) return 0;
    const Binary_Tree_Insert duplicate = insert(&values, *get_value(values, get_first(values)));
    if (duplicate.inserted || values.size != 7) return 0;
    const u32 first = get_first(values);
    if (!is_live_tree_node(values, first) || try_get_value(values, first) == nullptr || *try_get_value(values, first) != 1) {
        return 0;
    }
    if (is_live_tree_node(values, 0) || try_get_value(values, 0) != nullptr) return 0;
    const u32 four = find_node(values, 4);
    if (!remove(&values, 4) || !is_valid(values) || contains(values, 4)) return 0;
    if (is_live_tree_node(values, four) || try_get_value(values, four) != nullptr) return 0;

    constexpr int expected[] = {1, 2, 3, 5, 6, 7};
    if (hash(values) != hash_range(expected, 6)) return 0;
    shrink_to_fit(&values);
    if (values.nodes.capacity != values.nodes.size || !is_valid(values)) return 0;
    if (hash(values) != hash_range(expected, 6)) return 0;

    Binary_Tree<int> same{};
    for (int item : expected) {
        if (!insert(&same, item).inserted) return 0;
    }
    if (!(values == same)) return 0;

    clear(&values);
    if (!is_empty(values) || !is_valid(values)) return 0;
    destroy(&values);
    destroy(&same);
    return 1;
}

void check_order(const Binary_Tree<int> &tree, const int *expected, usize count) {
    CHECK(is_valid(tree));
    CHECK(tree.size == count);
    usize index = 0;
    for (int value : tree) {
        CHECK(index < count);
        CHECK(value == expected[index]);
        index += 1;
    }
    CHECK(index == count);
    if (count == 0) {
        CHECK(get_first(tree) == 0);
        CHECK(get_last(tree) == 0);
        return;
    }
    CHECK(*get_value(tree, get_first(tree)) == expected[0]);
    CHECK(*get_value(tree, get_last(tree)) == expected[count - 1]);
    CHECK(hash(tree) == hash_range(expected, count));

    u32 node = get_last(tree);
    index = count;
    while (node != 0) {
        index -= 1;
        CHECK(*get_value(tree, node) == expected[index]);
        node = get_previous(tree, node);
    }
    CHECK(index == 0);
}

void insert_keys(Binary_Tree<int> *tree, const int *keys, usize count) {
    for (usize index = 0; index < count; index += 1) {
        const Binary_Tree_Insert result = insert(tree, keys[index]);
        CHECK(result.inserted);
        CHECK(is_valid(*tree));
    }
}

} // namespace

void test_binary_tree() {
    CHECK(comptime_binary_tree() == 1);
    Binary_Tree<int> values{};
    CHECK(is_empty(values));
    CHECK(is_valid(values));
    CHECK(to_string_view(format<64>("%", values)) == "[]");
    CHECK(hash(values) == hash_range(static_cast<const int *>(nullptr), 0));

    int ascending[24];
    for (int item = 0; item < 24; item += 1) {
        ascending[item] = item + 1;
    }
    insert_keys(&values, ascending, 24);
    check_order(values, ascending, 24);
    CHECK(to_string_view(format<128>("%", values)) ==
          "[1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24]");
    CHECK(!insert(&values, *get_value(values, get_first(values))).inserted);
    for (int item = 1; item <= 24; item += 1) {
        CHECK(remove(&values, item));
        CHECK(is_valid(values));
        CHECK(!contains(values, item));
    }
    CHECK(is_empty(values));
    destroy(&values);

    Binary_Tree<int> descending_keys{};
    for (int item = 24; item >= 1; item -= 1) {
        CHECK(insert(&descending_keys, item).inserted);
        CHECK(is_valid(descending_keys));
    }
    check_order(descending_keys, ascending, 24);
    destroy(&descending_keys);

    int ordered[64];
    int shuffled[64];
    for (int item = 0; item < 64; item += 1) {
        ordered[item]  = item + 1;
        shuffled[item] = item + 1;
    }
    u32 state = 0x12345678u;
    for (int index = 63; index > 0; index -= 1) {
        state = state * 1664525u + 1013904223u;
        const int swap_index = static_cast<int>(state % static_cast<u32>(index + 1));
        swap(&shuffled[index], &shuffled[swap_index]);
    }

    Binary_Tree<int> mixed{};
    Binary_Tree<s64> widened{};
    insert_keys(&mixed, shuffled, 64);
    for (int key : shuffled) {
        CHECK(insert(&widened, static_cast<s64>(key)).inserted);
    }
    CHECK(mixed == widened);
    check_order(mixed, ordered, 64);
    const u32 removed = find_node(mixed, 32);
    CHECK(removed != 0);
    remove_node(&mixed, removed);
    CHECK(!contains(mixed, 32));
    const Binary_Tree_Insert reused = insert(&mixed, 32);
    CHECK(reused.inserted);
    CHECK(reused.node == removed);
    CHECK(is_valid(mixed));
    for (int key : shuffled) {
        CHECK(remove(&mixed, key));
        CHECK(is_valid(mixed));
    }
    CHECK(is_empty(mixed));
    CHECK(!remove(&mixed, 1));
    destroy(&mixed);
    destroy(&widened);

    Binary_Tree<int> reversed{};
    for (int item = 1; item <= 5; item += 1) {
        CHECK(insert(&reversed, item, descending).inserted);
    }
    CHECK(is_valid(reversed, descending));
    constexpr int high_first[] = {5, 4, 3, 2, 1};
    CHECK(hash(reversed) == hash_range(high_first, 5));
    CHECK(to_string_view(format<32>("%", reversed)) == "[5, 4, 3, 2, 1]");
    CHECK(*get_value(reversed, get_first(reversed)) == 5);
    CHECK(min(reversed) == *get_value(reversed, get_first(reversed)));
    CHECK(max(reversed) == *get_value(reversed, get_last(reversed)));
    CHECK(min(reversed) == 5);
    CHECK(max(reversed) == 1);
    destroy(&reversed);

    Binary_Tree<Pair> pairs{};
    CHECK(insert(&pairs, {.key = 1, .tag = 0}, pair_key_less).inserted);
    const Binary_Tree_Insert kept = insert(&pairs, {.key = 1, .tag = 5}, pair_key_less);
    CHECK(!kept.inserted);
    CHECK(pairs.size == 1);
    CHECK(get_value(pairs, kept.node)->tag == 0);
    destroy(&pairs);

    Binary_Tree<u8> bytes{};
    CHECK(insert(&bytes, u8{2}).inserted);
    CHECK(insert(&bytes, u8{1}).inserted);
    CHECK(insert(&bytes, u8{3}).inserted);
    constexpr u8 raw[] = {1, 2, 3};
    CHECK(hash(bytes) == hash_range(raw, 3));
    destroy(&bytes);

    Binary_Tree<int> fresh{};
    CHECK(insert(&fresh, 1).inserted);
    CHECK(insert(&fresh, 2).inserted);
    clear(&fresh);
    CHECK(is_valid(fresh));
    CHECK(insert(&fresh, 3).inserted);
    CHECK(is_valid(fresh));
    destroy(&fresh);

    Arena arena{};
    Arena_Options options{};
    options.initial_capacity = 4096;
    init(&arena, options);
    Binary_Tree<int> from_arena{};
    init_with_allocator(&from_arena, to_allocator(&arena));
    CHECK(insert(&from_arena, 2).inserted);
    CHECK(insert(&from_arena, 1).inserted);
    CHECK(is_valid(from_arena));
    CHECK(*get_value(from_arena, get_first(from_arena)) == 1);
    destroy(&from_arena);
    destroy(&arena);

    {
        NOSTD_TEMPORARY_SCOPE();
        NOSTD_PUSH_ALLOCATOR(get_temporary_allocator());
        Binary_Tree<int> temporary{};
        CHECK(insert(&temporary, 8).inserted);
        CHECK(insert(&temporary, 3).inserted);
        CHECK(*get_value(temporary, get_first(temporary)) == 3);
        destroy(&temporary);
    }
    destroy_temporary_storage();

    Binary_Tree<int> fitted{};
    reserve(&fitted, 32);
    const Binary_Tree_Insert low  = insert(&fitted, 1);
    const Binary_Tree_Insert high = insert(&fitted, 3);
    CHECK(low.inserted && high.inserted);
    CHECK(fitted.nodes.capacity > fitted.nodes.size);
    shrink_to_fit(&fitted);
    CHECK(fitted.nodes.capacity == fitted.nodes.size);
    CHECK(is_valid(fitted));
    CHECK(*get_value(fitted, low.node) == 1);
    CHECK(*get_value(fitted, high.node) == 3);
    CHECK(remove(&fitted, 1));
    shrink_to_fit(&fitted);
    CHECK(fitted.nodes.capacity == fitted.nodes.size);
    CHECK(is_valid(fitted));
    CHECK(*get_value(fitted, high.node) == 3);
    destroy(&fitted);
}
