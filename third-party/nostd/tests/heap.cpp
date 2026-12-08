#include <nostd/format.hpp>
#include <nostd/hash.hpp>
#include <nostd/heap.hpp>
#include <nostd/mem/arena.hpp>
#include <nostd/mem/temporary_storage.hpp>
#include <nostd/string_view.hpp>

#include "check.hpp"

using namespace nostd;

namespace {

[[nodiscard]] constexpr bool greater_int(const int &left, const int &right) noexcept {
    return right < left;
}

constexpr int comptime_heap() noexcept {
    int status = 1;
    Heap<int> values{};
    push(&values, 4);
    push(&values, 3);
    push(&values, 2);
    push(&values, 1);
    if (!is_valid(values) || get_top(&values) == nullptr || *get_top(&values) != 1) status = 2;
    push(&values, *get_top(&values));
    if (status == 1 && !is_valid(values)) status = 3;
    if (status == 1 && (min(values) != 1 || max(values) != 4 || count(values, 1) != 2)) status = 18;
    if (status == 1 && min(values) != *get_top(&values)) status = 19;
    if (status == 1 && (!find_index(values, 3).found || to_slice(values).size != values.items.size)) status = 20;
    const Heap<int> &frozen_heap = values;
    const Slice<const int> heap_view = frozen_heap;
    Slice<int> heap_editable = values;
    if (status == 1 && (heap_view.size != values.items.size || heap_editable.size != heap_view.size)) status = 22;
    if (status == 1 && heap_view.size > 0 && heap_editable[0] != heap_view[0]) status = 23;

    Heap<int> copy{};
    push(&copy, 4);
    push(&copy, 3);
    push(&copy, 2);
    push(&copy, 1);
    push(&copy, 1);
    if (status == 1 && values != copy) status = 4;
    if (status == 1 && hash(values) != hash(copy)) status = 5;
    if (status == 1 && pop(&values) != 1) status = 6;
    if (status == 1 && pop(&values) != 1) status = 7;
    if (status == 1 && pop(&values) != 2) status = 8;
    shrink_to_fit(&values);
    if (status == 1 && (values.items.capacity != 2 || !is_valid(values))) status = 13;
    if (status == 1 && pop(&values) != 3) status = 14;
    if (status == 1 && pop(&values) != 4) status = 15;

    Heap<int> maximum{};
    push(&maximum, 1, greater_int);
    push(&maximum, 3, greater_int);
    push(&maximum, 2, greater_int);
    if (status == 1 && (!is_valid(maximum, greater_int) || *get_top(&maximum) != 3)) status = 9;
    if (status == 1 && (min(maximum) != 1 || max(maximum) != 3)) status = 21;
    if (status == 1 && pop(&maximum, greater_int) != 3) status = 10;
    if (status == 1 && pop(&maximum, greater_int) != 2) status = 11;

    clear(&values);
    if (status == 1 && (!is_empty(values) || !is_valid(values))) status = 12;
    const Heap_Pop_Result<int> empty = try_pop(&values);
    if (status == 1 && (empty.popped || !is_empty(values))) status = 16;
    Heap<int> once{};
    push(&once, 9);
    const Heap_Pop_Result<int> got = try_pop(&once, greater_int);
    if (status == 1 && (!got.popped || got.value != 9 || !is_empty(once))) status = 17;
    destroy(&once);
    destroy(&values);
    destroy(&copy);
    destroy(&maximum);
    return status;
}

void push_shuffled(Heap<int> *heap) noexcept {
    u32 state = 0x12345678u;
    int keys[32];
    for (int index = 0; index < 32; index += 1) {
        keys[index] = index + 1;
    }
    for (int index = 31; index > 0; index -= 1) {
        state = state * 1664525u + 1013904223u;
        const int swap_index = static_cast<int>(state % static_cast<u32>(index + 1));
        swap(&keys[index], &keys[swap_index]);
    }
    for (int key : keys) {
        push(heap, key);
        CHECK(is_valid(*heap));
    }
}

} // namespace

void test_heap() {
    CHECK(comptime_heap() == 1);
    Heap<int> values{};
    CHECK(is_empty(values));
    CHECK(get_top(&values) == nullptr);
    CHECK(is_valid(values));
    CHECK(to_string_view(format<64>("%", values)) == "[]");
    CHECK(hash(values) == hash_range(static_cast<const int *>(nullptr), 0));

    push_shuffled(&values);
    CHECK(values.items.size == 32);
    CHECK(values.items.capacity >= 32);
    CHECK(is_valid(values.items.allocator));
    push(&values, *get_top(&values));
    CHECK(is_valid(values));
    CHECK(contains(values, 1));
    CHECK(!contains(values, 99));
    CHECK(hash(values) == hash_range(values.items.data, values.items.size));
    CHECK(to_string_view(format<256>("%", values)) == to_string_view(format<256>("%", values.items)));

    int previous = 0;
    bool have_previous = false;
    while (!is_empty(values)) {
        const int value = pop(&values);
        CHECK(is_valid(values));
        if (have_previous) CHECK(previous <= value);
        previous = value;
        have_previous = true;
    }
    CHECK(previous == 32);

    Heap<int> left{};
    Heap<int> right{};
    push(&left, 1);
    push(&left, 3);
    push(&left, 2);
    push(&right, 1);
    push(&right, 2);
    push(&right, 3);
    CHECK(is_valid(left));
    CHECK(is_valid(right));
    CHECK(min(left) == 1);
    CHECK(min(left) == *get_top(&left));
    CHECK(max(left) == 3);
    CHECK(count(left, 2) == 1);
    const Find_Index two = find_index(left, 2);
    CHECK(two.found && left.items[two.index] == 2);
    CHECK(to_slice(left).size == left.items.size);
    CHECK(to_slice(&left).size == left.items.size);
    Slice<int> editable = left;
    const Heap<int> &frozen_heap = left;
    const Slice<const int> heap_view = frozen_heap;
    CHECK(editable.size == left.items.size && heap_view.size == editable.size);
    CHECK(editable[0] == left.items[0] && heap_view[0] == left.items[0]);
    CHECK(is_valid(left));
    CHECK(left != right);
    CHECK(hash(left) != hash(right));
    destroy(&left);
    destroy(&right);

    Heap<int> indexed{};
    for (int item = 1; item <= 7; item += 1) {
        push(&indexed, item);
    }
    remove(&indexed, 0);
    CHECK(is_valid(indexed));
    remove(&indexed, indexed.items.size - 1);
    CHECK(is_valid(indexed));
    remove(&indexed, indexed.items.size / 2);
    CHECK(is_valid(indexed));
    int last = 0;
    while (!is_empty(indexed)) {
        const int value = pop(&indexed);
        CHECK(last <= value);
        last = value;
    }
    destroy(&indexed);

    Heap<int> maximum{};
    push(&maximum, 1, greater_int);
    push(&maximum, 3, greater_int);
    push(&maximum, 2, greater_int);
    CHECK(is_valid(maximum, greater_int));
    CHECK(!is_valid(maximum));
    CHECK(*get_top(&maximum) == 3);
    CHECK(min(maximum) == 1);
    CHECK(max(maximum) == 3);
    CHECK(pop(&maximum, greater_int) == 3);
    CHECK(pop(&maximum, greater_int) == 2);
    CHECK(pop(&maximum, greater_int) == 1);
    destroy(&maximum);

    Heap<u8> bytes{};
    push(&bytes, u8{3});
    push(&bytes, u8{1});
    push(&bytes, u8{2});
    CHECK(hash(bytes) == hash_range(bytes.items.data, bytes.items.size));
    CHECK(to_string_view(format<32>("%", bytes)) == "[1, 3, 2]");
    destroy(&bytes);

    Heap<s64> widened{};
    push(&widened, s64{1});
    push(&widened, s64{3});
    push(&widened, s64{2});
    Heap<int> narrowed{};
    push(&narrowed, 1);
    push(&narrowed, 3);
    push(&narrowed, 2);
    CHECK(narrowed == widened);
    push(&widened, s64{4});
    CHECK(narrowed != widened);
    destroy(&widened);
    destroy(&narrowed);

    Arena arena{};
    Arena_Options options{};
    options.initial_capacity = 4096;
    init(&arena, options);
    Heap<int> from_arena{};
    init_with_allocator(&from_arena, to_allocator(&arena));
    push(&from_arena, 4);
    push(&from_arena, 1);
    CHECK(*get_top(&from_arena) == 1);
    destroy(&from_arena);
    destroy(&arena);

    {
        NOSTD_TEMPORARY_SCOPE();
        NOSTD_PUSH_ALLOCATOR(get_temporary_allocator());
        Heap<int> temporary{};
        push(&temporary, 8);
        push(&temporary, 3);
        CHECK(*get_top(&temporary) == 3);
        CHECK(temporary.items.capacity == ARRAY_MIN_CAPACITY);
        destroy(&temporary);
    }
    destroy_temporary_storage();

    Heap<int> fitted{};
    for (int item = 1; item <= 9; item += 1) {
        push(&fitted, item);
    }
    CHECK(pop(&fitted) == 1);
    CHECK(fitted.items.capacity > fitted.items.size);
    shrink_to_fit(&fitted);
    CHECK(fitted.items.capacity == fitted.items.size);
    CHECK(is_valid(fitted));
    CHECK(*get_top(&fitted) == 2);
    clear(&fitted);
    shrink_to_fit(&fitted);
    CHECK(fitted.items.data == nullptr);
    CHECK(fitted.items.capacity == 0);
    push(&fitted, 6);
    CHECK(*get_top(&fitted) == 6);
    destroy(&fitted);
}
