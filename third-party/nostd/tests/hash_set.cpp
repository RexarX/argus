#include <nostd/chars.hpp>
#include <nostd/format.hpp>
#include <nostd/hash.hpp>
#include <nostd/hash_set.hpp>
#include <nostd/mem/arena.hpp>
#include <nostd/mem/common.hpp>
#include <nostd/mem/temporary_storage.hpp>
#include <nostd/string_view.hpp>

#include "check.hpp"

using namespace nostd;

namespace {

struct Point {
    s32 x = 0;
    s32 y = 0;
};

struct Ranked {
    s32 group = 0;
    s32 order = 0;
};

struct Label {
    s32 id  = 0;
    s32 tag = 0;
};

struct Constant_Hash {
    [[nodiscard]] constexpr u64 operator()(int) const noexcept {
        return 1;
    }
};

struct Case_Insensitive_Hash {
    [[nodiscard]] constexpr u64 operator()(String_View text) const noexcept {
        u64 result = FNV_64_OFFSET_BIAS;
        for (usize index = 0; index < text.size; index += 1) {
            const char lowered = to_lower(text[index]);
            result             = fnv1a_hash(&lowered, 1, result);
        }
        return result;
    }
};

struct Case_Insensitive_Equal {
    [[nodiscard]] constexpr bool operator()(String_View left, String_View right) const noexcept {
        if (left.size != right.size) return false;
        for (usize index = 0; index < left.size; index += 1) {
            if (to_lower(left[index]) != to_lower(right[index])) return false;
        }
        return true;
    }
};

struct Id_Hash {
    [[nodiscard]] constexpr u64 operator()(Label value) const noexcept {
        return hash(value.id);
    }
};

struct Id_Equal {
    [[nodiscard]] constexpr bool operator()(Label left, Label right) const noexcept {
        return left.id == right.id;
    }
};

[[nodiscard]] constexpr bool operator==(Point left, Point right) noexcept {
    return left.x == right.x && left.y == right.y;
}

[[nodiscard]] constexpr bool operator==(Ranked left, Ranked right) noexcept {
    return left.group == right.group && left.order == right.order;
}

[[nodiscard]] constexpr bool operator==(Label left, Label right) noexcept {
    return left.id == right.id && left.tag == right.tag;
}

[[nodiscard]] constexpr u64 hash(Point value) noexcept {
    return hash_fields(value.x, value.y);
}

[[nodiscard]] constexpr u64 hash(Ranked value) noexcept {
    return hash_fields(value.group, value.order);
}

[[nodiscard]] constexpr bool greater_int(const int &left, const int &right) noexcept {
    return right < left;
}

[[nodiscard]] constexpr bool group_less(const Ranked &left, const Ranked &right) noexcept {
    return left.group < right.group;
}

constexpr int comptime_hash_set() noexcept {
    int status = 1;
    Hash_Set<int> values{};
    if (!add(&values, 2) || !add(&values, 1) || !add(&values, 3)) status = 2;
    if (status == 1 && add(&values, 1)) status = 3;
    if (status == 1 && (!is_valid(values) || !contains(values, 1) || find(values, 1) == nullptr || *find(values, 1) != 1)) {
        status = 4;
    }
    if (status == 1 && (min(values) != 1 || max(values) != 3 || count(values, 2) != 1 || count(values, 9) != 0)) status = 5;
    if (status == 1 && (is_sorted(values) || to_string_view(format<32>("%", values)) != "{2, 1, 3}")) status = 6;

    int key_sum = 0;
    for (const int key : values) {
        key_sum += key;
    }
    if (status == 1 && key_sum != 6) status = 7;

    const u64 hashed = hash(values);
    sort(&values);
    if (status == 1 && (!is_sorted(values) || !is_valid(values) || hash(values) != hashed)) status = 8;
    if (status == 1 && (find(values, 3) == nullptr || to_string_view(format<32>("%", values)) != "{1, 2, 3}")) status = 9;

    Hash_Set<int> copy{};
    if (!add(&copy, 3) || !add(&copy, 1) || !add(&copy, 2)) status = 10;
    if (status == 1 && (values != copy || hash(values) != hash(copy))) status = 11;
    if (status == 1 && (!remove(&values, 2) || contains(values, 2) || !is_valid(values))) status = 12;
    if (status == 1 && remove(&values, 2)) status = 13;

    const usize kept_slots = values.slots.size;
    clear(&values);
    if (status == 1 && (!is_empty(values) || !is_valid(values) || values.slots.size != kept_slots)) status = 14;
    if (status == 1 && to_string_view(format<8>("%", values)) != "{}") status = 15;

    destroy(&copy);
    destroy(&values);
    return status;
}

} // namespace

void test_hash_set() {
    CHECK(comptime_hash_set() == 1);

    Hash_Set<int> values{};
    CHECK(is_empty(values));
    CHECK(is_valid(values));
    CHECK(is_sorted(values));
    CHECK(find(&values, 1) == nullptr);
    CHECK(count(values, 1) == 0);
    CHECK(to_string_view(format<8>("%", values)) == "{}");
    CHECK(hash(values) == hash(Hash_Set<int>{}));

    CHECK(add(&values, 0));
    CHECK(add(&values, -1));
    CHECK(add(&values, 1));
    CHECK(!add(&values, 0));
    CHECK(values.entries.size == 3);
    CHECK(values.slots.size == HASH_TABLE_MIN_SLOTS);
    CHECK(is_power_of_two(values.slots.size));
    const int *stored = find(&values, 0);
    CHECK(stored != nullptr && stored == &values.entries.data[0].key);
    CHECK(to_string_view(format<32>("%", values)) == "{0, -1, 1}");
    destroy(&values);

    Hash_Set<int> grown{};
    for (int key = 0; key < 11; key += 1) {
        CHECK(add(&grown, key));
        CHECK(is_valid(grown));
    }
    CHECK(grown.slots.size == HASH_TABLE_MIN_SLOTS);
    CHECK(add(&grown, 11));
    CHECK(grown.slots.size == HASH_TABLE_MIN_SLOTS * 2);
    CHECK(is_valid(grown));
    destroy(&grown);

    Hash_Set<int> many{};
    for (int key = 0; key < 10000; key += 1) {
        CHECK(add(&many, key));
    }
    CHECK(is_power_of_two(many.slots.size));
    CHECK(many.entries.size * 100 < many.slots.size * HASH_TABLE_LOAD_PERCENT);
    bool all_found = true;
    for (int key = 0; key < 10000; key += 1) {
        if (!contains(many, key)) {
            all_found = false;
            break;
        }
    }
    CHECK(all_found);
    CHECK(is_valid(many));
    destroy(&many);

    Hash_Set<int> churn{};
    reserve(&churn, 16);
    const usize churn_slots = churn.slots.size;
    for (int round = 0; round < 50; round += 1) {
        CHECK(add(&churn, round));
        CHECK(is_valid(churn));
        CHECK(remove(&churn, round));
        CHECK(is_valid(churn));
    }
    CHECK(is_empty(churn));
    CHECK(churn.slots.size == churn_slots);
    for (int key = 0; key < 10; key += 1) {
        CHECK(add(&churn, key));
    }
    CHECK(churn.slots.size == churn_slots);
    CHECK(contains(churn, 9));
    CHECK(!contains(churn, 10));
    destroy(&churn);

    Hash_Set<int> reserved{};
    reserve(&reserved, 20);
    const usize reserved_slots = reserved.slots.size;
    for (int key = 0; key < 20; key += 1) {
        CHECK(add(&reserved, key));
    }
    CHECK(reserved.slots.size == reserved_slots);
    CHECK(is_valid(reserved));
    destroy(&reserved);

    Hash_Set<int> ordered{};
    CHECK(add(&ordered, 2));
    CHECK(add(&ordered, 1));
    CHECK(add(&ordered, 3));
    CHECK(!is_sorted(ordered));
    const u64 ordered_hash = hash(ordered);
    sort(&ordered);
    CHECK(is_sorted(ordered));
    CHECK(hash(ordered) == ordered_hash);
    CHECK(to_string_view(format<32>("%", ordered)) == "{1, 2, 3}");
    stable_sort(&ordered, greater_int);
    CHECK(is_sorted(ordered, greater_int));
    CHECK(to_string_view(format<32>("%", ordered)) == "{3, 2, 1}");
    CHECK(is_valid(ordered));
    destroy(&ordered);

    Hash_Set<Ranked> ranked{};
    CHECK(add(&ranked, Ranked{2, 1}));
    CHECK(add(&ranked, Ranked{1, 1}));
    CHECK(add(&ranked, Ranked{2, 2}));
    CHECK(add(&ranked, Ranked{1, 2}));
    stable_sort(&ranked, group_less);
    CHECK(is_sorted(ranked, group_less));
    s32 seen[4] = {};
    usize index = 0;
    for (const Ranked key : ranked) {
        seen[index] = key.group * 10 + key.order;
        index += 1;
    }
    CHECK(index == 4);
    CHECK(seen[0] == 11);
    CHECK(seen[1] == 12);
    CHECK(seen[2] == 21);
    CHECK(seen[3] == 22);
    CHECK(contains(ranked, Ranked{2, 2}));
    destroy(&ranked);

    Hash_Set<int> left{};
    Hash_Set<int> right{};
    CHECK(add(&left, 1));
    CHECK(add(&left, 3));
    CHECK(add(&right, 3));
    CHECK(add(&right, 1));
    CHECK(left == right);
    CHECK(hash(left) == hash(right));
    CHECK(add(&right, 4));
    CHECK(left != right);
    destroy(&left);
    destroy(&right);

    Hash_Set<String_View, Case_Insensitive_Hash, Case_Insensitive_Equal> names{};
    CHECK(add(&names, String_View{"Hello"}));
    CHECK(contains(names, String_View{"HELLO"}));
    CHECK(!add(&names, String_View{"hello"}));
    CHECK(names.entries.size == 1);
    CHECK(count(names, String_View{"Hello"}) == 1);
    CHECK(count(names, String_View{"HELLO"}) == 0);
    CHECK(is_valid(names));
    destroy(&names);

    Hash_Set<int, Constant_Hash> collided{};
    for (int key = 0; key < 32; key += 1) {
        CHECK(add(&collided, key));
    }
    CHECK(is_valid(collided));
    CHECK(!add(&collided, 7));
    CHECK(remove(&collided, 15));
    CHECK(!contains(collided, 15));
    CHECK(contains(collided, 31));
    CHECK(is_valid(collided));
    destroy(&collided);

    Hash_Set<Point> points{};
    CHECK(add(&points, Point{1, 2}));
    CHECK(add(&points, Point{2, 1}));
    CHECK(!add(&points, Point{1, 2}));
    CHECK(contains(points, Point{1, 2}));
    CHECK(!contains(points, Point{2, 2}));
    const Point *point = find(points, Point{1, 2});
    CHECK(point != nullptr && point->y == 2);
    CHECK(is_valid(points));
    destroy(&points);

    Hash_Set<Label, Id_Hash, Id_Equal> labels{};
    CHECK(add(&labels, Label{1, 10}));
    CHECK(contains(labels, Label{1, 99}));
    CHECK(!add(&labels, Label{1, 4}));
    CHECK(labels.entries.size == 1);
    CHECK(count(labels, Label{1, 10}) == 1);
    CHECK(count(labels, Label{1, 99}) == 0);
    CHECK(find(labels, Label{1, 0})->tag == 10);
    CHECK(is_valid(labels));
    destroy(&labels);

    Hash_Set<int> fitted{};
    for (int key = 0; key < 20; key += 1) {
        CHECK(add(&fitted, key));
    }
    CHECK(fitted.slots.size > HASH_TABLE_MIN_SLOTS);
    for (int key = 0; key < 18; key += 1) {
        CHECK(remove(&fitted, key));
    }
    const usize grown_slots = fitted.slots.size;
    shrink_to_fit(&fitted);
    CHECK(fitted.slots.size < grown_slots);
    CHECK(fitted.slots.size == HASH_TABLE_MIN_SLOTS);
    CHECK(contains(fitted, 18));
    CHECK(contains(fitted, 19));
    CHECK(is_valid(fitted));
    clear(&fitted);
    shrink_to_fit(&fitted);
    CHECK(fitted.entries.data == nullptr);
    CHECK(fitted.slots.data == nullptr);
    CHECK(fitted.entries.capacity == 0);
    CHECK(fitted.slots.capacity == 0);
    CHECK(add(&fitted, 6));
    CHECK(contains(fitted, 6));
    destroy(&fitted);

    Hash_Set<s64> wide_keys{};
    CHECK(add(&wide_keys, s64{7}));
    CHECK(contains(wide_keys, 7));
    CHECK(find(wide_keys, 7) != nullptr && *find(wide_keys, 7) == 7);
    CHECK(count(wide_keys, 7) == 1);
    CHECK(remove(&wide_keys, 7));
    CHECK(!contains(wide_keys, 7));
    destroy(&wide_keys);

    Hash_Set<String_View> words{};
    CHECK(add(&words, String_View{"hello"}));
    CHECK(contains(words, "hello"));
    CHECK(find(words, "hello") != nullptr);
    CHECK(remove(&words, "hello"));
    destroy(&words);

    Arena arena{};
    Arena_Options options{};
    options.initial_capacity = 4096;
    init(&arena, options);
    Hash_Set<int> from_arena{};
    init_with_allocator(&from_arena, to_allocator(&arena));
    CHECK(add(&from_arena, 4));
    CHECK(contains(from_arena, 4));
    CHECK(is_valid(from_arena));
    destroy(&from_arena);
    destroy(&arena);

    {
        NOSTD_TEMPORARY_SCOPE();
        NOSTD_PUSH_ALLOCATOR(get_temporary_allocator());
        Hash_Set<int> temporary{};
        CHECK(add(&temporary, 8));
        CHECK(add(&temporary, 3));
        CHECK(contains(temporary, 3));
        CHECK(temporary.slots.size == HASH_TABLE_MIN_SLOTS);
        CHECK(is_valid(temporary.entries.allocator));
        destroy(&temporary);
    }
    destroy_temporary_storage();
}
