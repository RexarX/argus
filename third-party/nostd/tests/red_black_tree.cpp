#include <nostd/binary_tree.hpp>
#include <nostd/format.hpp>
#include <nostd/hash.hpp>
#include <nostd/mem/arena.hpp>
#include <nostd/mem/temporary_storage.hpp>
#include <nostd/red_black_tree.hpp>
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

constexpr int comptime_red_black_tree() noexcept {
    Red_Black_Tree<int> values{};
    for (int item = 1; item <= 7; item += 1) {
        const Red_Black_Tree_Insert result = insert(&values, item);
        if (!result.inserted || !is_valid(values)) return 0;
    }
    if (min(values) != 1 || max(values) != 7) return 0;
    if (min(values) != *get_value(values, get_first(values))) return 0;
    if (max(values) != *get_value(values, get_last(values))) return 0;
    if (insert(&values, *get_value(values, get_first(values))).inserted) return 0;
    const u32 first = get_first(values);
    if (!is_live_node(values, first) || try_get_value(values, first) == nullptr || *try_get_value(values, first) != *get_value(values, first)) {
        return 0;
    }
    if (is_live_node(values, 0) || try_get_value(values, 0) != nullptr) return 0;
    const u32 one = find_node(values, 1);
    shrink_to_fit(&values);
    if (values.nodes.capacity != values.nodes.size || !is_valid(values)) return 0;
    if (!remove(&values, 1) || !is_valid(values)) return 0;
    if (is_live_node(values, one) || try_get_value(values, one) != nullptr) return 0;
    for (int item = 7; item >= 2; item -= 1) {
        if (!remove(&values, item) || !is_valid(values)) return 0;
    }
    if (!is_empty(values)) return 0;
    destroy(&values);
    return 1;
}

void check_order(const Red_Black_Tree<int> &tree, const int *expected, usize count) {
    CHECK(is_valid(tree));
    CHECK(tree.size == count);
    usize index = 0;
    for (const int &value : tree) {
        CHECK(index < count);
        CHECK(value == expected[index]);
        index += 1;
    }
    CHECK(index == count);
    if (count == 0) return;
    CHECK(*get_value(tree, get_first(tree)) == expected[0]);
    CHECK(*get_value(tree, get_last(tree)) == expected[count - 1]);
    CHECK(hash(tree) == hash_range(expected, count));
}

} // namespace

void test_red_black_tree() {
    CHECK(comptime_red_black_tree() == 1);
    Red_Black_Tree<int> values{};
    CHECK(is_empty(values));
    CHECK(is_valid(values));
    CHECK(to_string_view(format<64>("%", values)) == "[]");
    CHECK(hash(values) == hash_range(static_cast<const int *>(nullptr), 0));

    int ascending[64];
    int shuffled[64];
    for (int item = 0; item < 64; item += 1) {
        ascending[item] = item + 1;
        shuffled[item]  = item + 1;
    }
    u32 state = 0x12345678u;
    for (int index = 63; index > 0; index -= 1) {
        state = state * 1664525u + 1013904223u;
        const int swap_index = static_cast<int>(state % static_cast<u32>(index + 1));
        swap(&shuffled[index], &shuffled[swap_index]);
    }

    Binary_Tree<int> unbalanced{};
    for (int key : shuffled) {
        CHECK(insert(&values, key).inserted);
        CHECK(is_valid(values));
        CHECK(insert(&unbalanced, key).inserted);
    }
    check_order(values, ascending, 64);
    CHECK(hash(values) == hash(unbalanced));
    CHECK(to_string_view(format<512>("%", values)) == to_string_view(format<512>("%", unbalanced)));
    destroy(&unbalanced);

    Red_Black_Tree<int> forward{};
    for (int key : ascending) {
        CHECK(insert(&forward, key).inserted);
    }
    CHECK(values == forward);
    CHECK(hash(values) == hash(forward));
    destroy(&forward);

    for (int key : shuffled) {
        CHECK(remove(&values, key));
        CHECK(is_valid(values));
        CHECK(!contains(values, key));
    }
    CHECK(is_empty(values));
    CHECK(is_valid(values));
    destroy(&values);

    Red_Black_Tree<int> chain{};
    for (int item = 1; item <= 32; item += 1) {
        CHECK(insert(&chain, item).inserted);
        CHECK(is_valid(chain));
    }
    for (int item = 1; item <= 32; item += 1) {
        CHECK(remove(&chain, item));
        CHECK(is_valid(chain));
    }
    for (int item = 32; item >= 1; item -= 1) {
        CHECK(insert(&chain, item).inserted);
    }
    CHECK(is_valid(chain));
    for (int item = 32; item >= 1; item -= 1) {
        CHECK(remove(&chain, item));
        CHECK(is_valid(chain));
    }
    destroy(&chain);

    Red_Black_Tree<int> reused{};
    CHECK(insert(&reused, 2).inserted);
    CHECK(insert(&reused, 1).inserted);
    CHECK(insert(&reused, 3).inserted);
    const u32 removed = find_node(reused, 2);
    remove_node(&reused, removed);
    const Red_Black_Tree_Insert again = insert(&reused, 4);
    CHECK(again.inserted);
    CHECK(again.node == removed);
    CHECK(is_valid(reused));
    CHECK(!insert(&reused, *get_value(reused, get_first(reused))).inserted);
    destroy(&reused);

    Red_Black_Tree<int> reversed{};
    for (int item = 1; item <= 5; item += 1) {
        CHECK(insert(&reversed, item, descending).inserted);
    }
    CHECK(is_valid(reversed, descending));
    constexpr int high_first[] = {5, 4, 3, 2, 1};
    CHECK(hash(reversed) == hash_range(high_first, 5));
    CHECK(to_string_view(format<32>("%", reversed)) == "[5, 4, 3, 2, 1]");
    CHECK(min(reversed) == *get_value(reversed, get_first(reversed)));
    CHECK(max(reversed) == *get_value(reversed, get_last(reversed)));
    CHECK(min(reversed) == 5);
    CHECK(max(reversed) == 1);
    destroy(&reversed);

    Red_Black_Tree<Pair> pairs{};
    CHECK(insert(&pairs, Pair{.key = 1, .tag = 0}, pair_key_less).inserted);
    const Red_Black_Tree_Insert kept = insert(&pairs, Pair{.key = 1, .tag = 5}, pair_key_less);
    CHECK(!kept.inserted);
    CHECK(pairs.size == 1);
    destroy(&pairs);

    Red_Black_Tree<u8> bytes{};
    CHECK(insert(&bytes, u8{2}).inserted);
    CHECK(insert(&bytes, u8{1}).inserted);
    CHECK(insert(&bytes, u8{3}).inserted);
    constexpr u8 raw[] = {1, 2, 3};
    CHECK(hash(bytes) == hash_range(raw, 3));
    CHECK(to_string_view(format<32>("%", bytes)) == "[1, 2, 3]");
    destroy(&bytes);

    Red_Black_Tree<int> fresh{};
    CHECK(insert(&fresh, 1).inserted);
    CHECK(insert(&fresh, 2).inserted);
    clear(&fresh);
    CHECK(is_valid(fresh));
    CHECK(insert(&fresh, 9).inserted);
    CHECK(is_valid(fresh));
    destroy(&fresh);

    Arena arena{};
    Arena_Options options{};
    options.initial_capacity = 4096;
    init(&arena, options);
    Red_Black_Tree<int> from_arena{};
    init_with_allocator(&from_arena, to_allocator(&arena));
    CHECK(insert(&from_arena, 2).inserted);
    CHECK(insert(&from_arena, 1).inserted);
    CHECK(insert(&from_arena, 3).inserted);
    CHECK(is_valid(from_arena));
    destroy(&from_arena);
    destroy(&arena);

    {
        NOSTD_TEMPORARY_SCOPE();
        NOSTD_PUSH_ALLOCATOR(get_temporary_allocator());
        Red_Black_Tree<int> temporary{};
        CHECK(insert(&temporary, 8).inserted);
        CHECK(insert(&temporary, 3).inserted);
        CHECK(*get_value(temporary, get_first(temporary)) == 3);
        destroy(&temporary);
    }
    destroy_temporary_storage();

    Red_Black_Tree<int> fitted{};
    reserve(&fitted, 32);
    const Red_Black_Tree_Insert low  = insert(&fitted, 1);
    const Red_Black_Tree_Insert high = insert(&fitted, 3);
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
