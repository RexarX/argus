#include <nostd/array.hpp>
#include <nostd/mem/arena.hpp>
#include <nostd/mem/bump.hpp>
#include <nostd/mem/temporary_storage.hpp>

#include "check.hpp"

using namespace nostd;

namespace {

int sum_ints(Slice<int> values) {
    int sum = 0;
    for (int value : values) {
        sum += value;
    }
    return sum;
}

int sum_const_ints(Slice<const int> values) {
    int sum = 0;
    for (int value : values) {
        sum += value;
    }
    return sum;
}

constexpr int comptime_static_array() noexcept {
    Static_Array<int, 4> fixed{};
    if (!try_append(&fixed, 1) || !try_append(&fixed, 2)) return 0;
    insert(&fixed, 0, fixed[1]);
    if (fixed[0] != 2 || fixed[1] != 1 || fixed[2] != 2) return 0;
    clear(&fixed);
    if (!try_append(&fixed, 6) || !try_append(&fixed, 7)) return 0;
    if (!try_append(&fixed, to_slice(&fixed))) return 0;
    if (fixed.size != 4 || fixed[0] != 6 || fixed[1] != 7 || fixed[2] != 6 || fixed[3] != 7) return 0;
    if (try_get(&fixed, 0) == nullptr || *try_get(&fixed, 0) != 6 || try_get(fixed, fixed.size) != nullptr) return 0;
    const Array_Pop_Result<int> popped = try_pop(&fixed);
    if (!popped.popped || popped.value != 7 || fixed.size != 3) return 0;
    clear(&fixed);
    const Array_Pop_Result<int> empty = try_pop(&fixed);
    if (empty.popped || empty.value != 0 || fixed.size != 0) return 0;
    return 1;
}

constexpr int comptime_array() noexcept {
    Array<int> values{};
    for (int item = 1; item <= 8; item += 1) {
        append(&values, item);
    }
    if (values.size != 8 || values.capacity != ARRAY_MIN_CAPACITY) return 0;
    if (try_get(&values, 0) == nullptr || *try_get(&values, 0) != 1 || try_get(values, values.size) != nullptr) return 0;
    append(&values, values[0]);
    if (values.size != 9 || values[8] != 1 || values.capacity != ARRAY_MIN_CAPACITY * 2) return 0;

    const usize before = values.size;
    append(&values, to_slice(&values));
    if (values.size != before * 2 || values[0] != 1 || values[before] != 1 || values[values.size - 1] != 1) return 0;

    insert(&values, 0, 42);
    if (values[0] != 42 || values[1] != 1) return 0;
    remove_ordered(&values, 0);
    if (values[0] != 1) return 0;
    remove_unordered(&values, 0);
    if (values[0] != 1) return 0;
    if (pop(&values) != 8) return 0;
    if (get_last(&values) == nullptr || *get_last(&values) != 7) return 0;

    clear(&values);
    if (!is_empty(values)) return 0;
    const Array_Pop_Result<int> empty = try_pop(&values);
    if (empty.popped || values.size != 0) return 0;
    resize(&values, 2);
    if (values.size != 2 || values[0] != 0 || values[1] != 0) return 0;
    shrink_to_fit(&values);
    if (values.capacity != 2 || values[0] != 0 || values[1] != 0) return 0;
    clear(&values);
    shrink_to_fit(&values);
    if (values.data != nullptr || values.capacity != 0) return 0;
    destroy(&values);
    return comptime_static_array();
}

} // namespace

void test_array() {
    CHECK(comptime_array() == 1);
    Array<int> values{};
    append(&values, 1);
    CHECK(values.size == 1);
    CHECK(values.capacity == ARRAY_MIN_CAPACITY);
    CHECK(is_valid(values.allocator));
    CHECK(values[0] == 1);
    for (int item = 2; item <= 8; item += 1) {
        append(&values, item);
    }
    CHECK(values.size == 8);
    CHECK(values.capacity == ARRAY_MIN_CAPACITY);
    append(&values, 9);
    CHECK(values.size == 9);
    CHECK(values.capacity == ARRAY_MIN_CAPACITY * 2);
    CHECK(values[8] == 9);

    append(&values, values[0]);
    CHECK(values[9] == 1);

    const int before_double = static_cast<int>(values.size);
    append(&values, to_slice(&values));
    CHECK(values.size == static_cast<usize>(before_double) * 2);
    CHECK(values[0] == 1);
    CHECK(values[before_double] == 1);

    insert(&values, 0, 7);
    CHECK(values[0] == 7);
    CHECK(values[1] == 1);
    insert(&values, values.size, 4);
    CHECK(values[values.size - 1] == 4);

    remove_ordered(&values, 0);
    CHECK(values[0] == 1);
    const int last = values[values.size - 1];
    remove_unordered(&values, 0);
    CHECK(values[0] == last);

    const int expected_pop = values[values.size - 1];
    CHECK(pop(&values) == expected_pop);

    clear(&values);
    CHECK(is_empty(values));
    CHECK(values.capacity > 0);
    resize(&values, 3);
    CHECK(values.size == 3);
    CHECK(values[0] == 0 && values[1] == 0 && values[2] == 0);

    int *raw = append_uninitialized(&values, 2);
    CHECK(raw != nullptr);
    raw[0] = 5;
    raw[1] = 6;
    CHECK(values.size == 5);
    CHECK(*get_last(&values) == 6);

    int total = 0;
    for (int item : values) {
        total += item;
    }
    CHECK(total == sum_ints(values));
    CHECK(sum_const_ints(values) == total);
    const Array<int> &frozen = values;
    CHECK(sum_const_ints(frozen) == total);
    Slice<int> view       = values;
    Slice<const int> view_const = frozen;
    CHECK(view.size == values.size);
    CHECK(view_const.size == values.size);
    CHECK(view[0] == values[0]);
    CHECK(contains(values, 5));
    CHECK(!contains(values, 99));
    CHECK(min(values) == 0);
    CHECK(max(values) == 6);
    CHECK(count(values, 0) == 3);
    Array<int> equal = create_array(to_slice(frozen));
    CHECK(equal == values);
    append(&equal, 1);
    CHECK(equal != values);
    destroy(&equal);
    const Find_Index five = find_index(values, 5);
    CHECK(five.found && values[five.index] == 5);

    destroy(&values);
    CHECK(values.data == nullptr);
    CHECK(values.size == 0);

    constexpr int source_items[] = {3, 4, 5};
    Array<int> copied = create_array(create_slice(source_items, 3));
    CHECK(copied.size == 3);
    CHECK(copied[0] == 3 && copied[2] == 5);
    destroy(&copied);

    Arena arena{};
    Arena_Options options{};
    options.initial_capacity = 4096;
    init(&arena, options);
    Array<int> from_arena{};
    init_with_allocator(&from_arena, to_allocator(&arena));
    append(&from_arena, 11);
    append(&from_arena, from_arena[0]);
    CHECK(from_arena.size == 2);
    CHECK(from_arena[0] == 11 && from_arena[1] == 11);
    destroy(&from_arena);
    destroy(&arena);

    Arena fixed{};
    Arena_Options fixed_options{};
    fixed_options.initial_capacity = 64;
    fixed_options.max_capacity     = 64;
    fixed_options.growth           = Arena_Growth::FIXED;
    init(&fixed, fixed_options);
    Array<int> tight{};
    init_with_allocator(&tight, to_allocator(&fixed));
    CHECK(try_reserve(&tight, 2));
    CHECK(tight.capacity == 2);
    int *kept = tight.data;
    CHECK(!try_reserve(&tight, 64));
    CHECK(tight.data == kept);
    CHECK(tight.capacity == 2);
    CHECK(tight.size == 0);
    destroy(&tight);
    destroy(&fixed);

    Array<int> fitted{};
    for (int item = 1; item <= 9; item += 1) {
        append(&fitted, item);
    }
    CHECK(fitted.capacity > fitted.size);
    for (int item = 0; item < 6; item += 1) {
        CHECK(pop(&fitted) == 9 - item);
    }
    CHECK(fitted.size == 3);
    shrink_to_fit(&fitted);
    CHECK(fitted.capacity == 3);
    CHECK(fitted[0] == 1 && fitted[1] == 2 && fitted[2] == 3);
    int *fitted_data = fitted.data;
    shrink_to_fit(&fitted);
    CHECK(fitted.data == fitted_data);
    CHECK(fitted.capacity == 3);
    clear(&fitted);
    shrink_to_fit(&fitted);
    CHECK(fitted.data == nullptr);
    CHECK(fitted.capacity == 0);
    append(&fitted, 4);
    CHECK(fitted[0] == 4);
    destroy(&fitted);

    Arena fit_arena{};
    Arena_Options fit_options{};
    fit_options.initial_capacity = 4096;
    init(&fit_arena, fit_options);
    Array<int> tail{};
    init_with_allocator(&tail, to_allocator(&fit_arena));
    reserve(&tail, 32);
    for (int item = 0; item < 4; item += 1) {
        append(&tail, item);
    }
    int *tail_data = tail.data;
    shrink_to_fit(&tail);
    CHECK(tail.data == tail_data);
    CHECK(tail.capacity == 4);
    CHECK(tail[3] == 3);
    destroy(&tail);
    destroy(&fit_arena);

    alignas(int) u8 blocked_storage[sizeof(int) * 5];
    Bump blocked_bump{};
    init(&blocked_bump, blocked_storage, sizeof(blocked_storage));
    Array<int> blocked{};
    init_with_allocator(&blocked, to_allocator(&blocked_bump));
    CHECK(try_reserve(&blocked, 4));
    for (int item = 1; item <= 4; item += 1) {
        append(&blocked, item);
    }
    CHECK(pop(&blocked) == 4);
    CHECK(allocate_array<int>(to_allocator(&blocked_bump), 1) != nullptr);
    int *blocked_data = blocked.data;
    CHECK(!try_shrink_to_fit(&blocked));
    CHECK(blocked.data == blocked_data);
    CHECK(blocked.capacity == 4);
    CHECK(blocked.size == 3);
    CHECK(blocked[0] == 1 && blocked[2] == 3);
    destroy(&blocked);

    {
        NOSTD_TEMPORARY_SCOPE();
        NOSTD_PUSH_ALLOCATOR(get_temporary_allocator());
        Array<int> temporary{};
        append(&temporary, 8);
        CHECK(temporary[0] == 8);
        CHECK(temporary.capacity == ARRAY_MIN_CAPACITY);
        destroy(&temporary);
    }
    destroy_temporary_storage();

    Static_Array<int, 2> fixed_values{};
    CHECK(is_empty(fixed_values));
    CHECK(!is_full(fixed_values));
    CHECK(get_capacity(fixed_values) == 2);
    CHECK(try_append(&fixed_values, 1));
    CHECK(try_append(&fixed_values, 2));
    CHECK(!try_append(&fixed_values, 3));
    CHECK(is_full(fixed_values));
    CHECK(fixed_values.size == 2);
    CHECK(fixed_values[0] == 1 && fixed_values[1] == 2);
    CHECK(sum_ints(fixed_values) == 3);
    CHECK(sum_const_ints(fixed_values) == 3);
    const Static_Array<int, 2> &frozen_fixed = fixed_values;
    CHECK(sum_const_ints(frozen_fixed) == 3);
    Slice<const int> fixed_view = frozen_fixed;
    CHECK(fixed_view.size == 2 && fixed_view[1] == 2);

    remove_ordered(&fixed_values, 0);
    CHECK(fixed_values.size == 1 && fixed_values[0] == 2);
    CHECK(try_append(&fixed_values, 9));
    CHECK(pop(&fixed_values) == 9);
    insert(&fixed_values, 0, 4);
    CHECK(fixed_values[0] == 4 && fixed_values[1] == 2);
    resize(&fixed_values, 1);
    CHECK(fixed_values.size == 1 && fixed_values[0] == 4);
    clear(&fixed_values);
    CHECK(is_empty(fixed_values));

    constexpr int extra[] = {6, 7};
    CHECK(try_append(&fixed_values, create_slice(extra, 2)));
    CHECK(fixed_values.size == 2);
    CHECK(fixed_values[0] == 6 && fixed_values[1] == 7);
    CHECK(min(fixed_values) == 6);
    CHECK(max(fixed_values) == 7);
    CHECK(count(fixed_values, 6) == 1);
    Static_Array<int, 4> wider{};
    CHECK(try_append(&wider, 6));
    CHECK(try_append(&wider, 7));
    CHECK(fixed_values == wider);
    CHECK(!try_append(&fixed_values, create_slice(extra, 1)));
}
