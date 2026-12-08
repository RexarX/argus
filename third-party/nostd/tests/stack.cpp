#include <nostd/format.hpp>
#include <nostd/hash.hpp>
#include <nostd/mem/arena.hpp>
#include <nostd/mem/temporary_storage.hpp>
#include <nostd/stack.hpp>
#include <nostd/string_view.hpp>

#include "check.hpp"

using namespace nostd;

namespace {

constexpr int comptime_stack() noexcept {
    Stack<int> values{};
    for (int item = 1; item <= 8; item += 1) {
        push(&values, item);
    }
    if (values.items.size != 8 || values.items.capacity != ARRAY_MIN_CAPACITY) return 0;
    if (min(values) != 1 || max(values) != 8 || count(values, 1) != 1) return 0;
    if (!contains(values, 4) || contains(values, 9) || !is_sorted(values)) return 0;
    const Find_Index four = find_index(values, 4);
    const Slice<const int> view = to_slice(values);
    Slice<int> editable = values;
    const Stack<int> &frozen_stack = values;
    const Slice<const int> view_const = frozen_stack;
    if (!four.found || four.index != 3 || view.size != 8 || view[0] != 1 || view[7] != 8) return 0;
    if (editable.size != view.size || editable[0] != 1 || view_const[7] != 8) return 0;
    push(&values, *get_top(&values));
    if (values.items.size != 9 || values.items.capacity != ARRAY_MIN_CAPACITY * 2) return 0;
    if (values.items[8] != 8) return 0;
    const Stack_Pop_Result<int> top = try_pop(&values);
    if (!top.popped || top.value != 8 || values.items.size != 8) return 0;
    push(&values, top.value);
    if (pop(&values) != 8) return 0;
    shrink_to_fit(&values);
    if (values.items.capacity != values.items.size || get_top(&values) == nullptr || *get_top(&values) != 8) return 0;

    Stack<int> same{};
    for (int item = 1; item <= 8; item += 1) {
        push(&same, item);
    }
    if (!(values == same) || hash(values) != hash(same)) return 0;
    push(&same, 1);
    if (values == same || hash(values) == hash(same)) return 0;

    clear(&values);
    if (!is_empty(values) || get_top(&values) != nullptr) return 0;
    const Stack_Pop_Result<int> empty = try_pop(&values);
    if (empty.popped || !is_empty(values)) return 0;
    destroy(&values);
    destroy(&same);
    return 1;
}

} // namespace

void test_stack() {
    CHECK(comptime_stack() == 1);
    Stack<int> values{};
    CHECK(is_empty(values));
    CHECK(get_top(&values) == nullptr);
    CHECK(to_string_view(format<64>("%", values)) == "[]");
    CHECK(hash(values) == hash_range(static_cast<const int *>(nullptr), 0));

    for (int item = 1; item <= 8; item += 1) {
        push(&values, item);
    }
    CHECK(values.items.size == 8);
    CHECK(values.items.capacity == ARRAY_MIN_CAPACITY);
    CHECK(is_valid(values.items.allocator));
    push(&values, *get_top(&values));
    CHECK(values.items.size == 9);
    CHECK(values.items.capacity == ARRAY_MIN_CAPACITY * 2);
    CHECK(values.items[8] == 8);
    CHECK(*get_top(&values) == 8);
    CHECK(pop(&values) == 8);
    CHECK(*get_top(&values) == 8);

    constexpr int expected[] = {1, 2, 3, 4, 5, 6, 7, 8};
    CHECK(hash(values) == hash_range(expected, 8));
    CHECK(to_string_view(format<64>("%", values)) == "[1, 2, 3, 4, 5, 6, 7, 8]");

    Stack<s64> widened{};
    for (s64 item = 1; item <= 8; item += 1) {
        push(&widened, item);
    }
    CHECK(values == widened);
    push(&widened, s64{8});
    CHECK(values != widened);
    destroy(&widened);

    Stack<u8> bytes{};
    const u8 raw[] = {1, 2, 3};
    for (u8 byte : raw) {
        push(&bytes, byte);
    }
    CHECK(hash(bytes) == hash_range(raw, 3));
    CHECK(to_string_view(format<64>("%", bytes)) == "[1, 2, 3]");
    destroy(&bytes);

    clear(&values);
    CHECK(is_empty(values));
    CHECK(values.items.capacity > 0);
    destroy(&values);
    CHECK(values.items.data == nullptr);
    CHECK(values.items.size == 0);

    Arena arena{};
    Arena_Options options{};
    options.initial_capacity = 4096;
    init(&arena, options);
    Stack<int> from_arena{};
    init_with_allocator(&from_arena, to_allocator(&arena));
    push(&from_arena, 11);
    push(&from_arena, *get_top(&from_arena));
    CHECK(from_arena.items.size == 2);
    CHECK(from_arena.items[0] == 11 && from_arena.items[1] == 11);
    destroy(&from_arena);
    destroy(&arena);

    {
        NOSTD_TEMPORARY_SCOPE();
        NOSTD_PUSH_ALLOCATOR(get_temporary_allocator());
        Stack<int> temporary{};
        push(&temporary, 8);
        CHECK(*get_top(&temporary) == 8);
        CHECK(temporary.items.capacity == ARRAY_MIN_CAPACITY);
        destroy(&temporary);
    }
    destroy_temporary_storage();

    Stack<int> reserved{};
    reserve(&reserved, 4);
    CHECK(reserved.items.capacity >= 4);
    push(&reserved, 1);
    const usize capacity = reserved.items.capacity;
    push(&reserved, 2);
    CHECK(reserved.items.capacity == capacity);
    destroy(&reserved);

    Stack<int> fitted{};
    for (int item = 1; item <= 9; item += 1) {
        push(&fitted, item);
    }
    CHECK(pop(&fitted) == 9);
    CHECK(fitted.items.capacity > fitted.items.size);
    shrink_to_fit(&fitted);
    CHECK(fitted.items.capacity == fitted.items.size);
    CHECK(*get_top(&fitted) == 8);
    clear(&fitted);
    shrink_to_fit(&fitted);
    CHECK(fitted.items.data == nullptr);
    CHECK(fitted.items.capacity == 0);
    push(&fitted, 1);
    CHECK(*get_top(&fitted) == 1);
    destroy(&fitted);

    Stack<int> mixed{};
    push(&mixed, 4);
    push(&mixed, 1);
    push(&mixed, 3);
    push(&mixed, 2);
    push(&mixed, 2);
    CHECK(!is_sorted(mixed));
    CHECK(min(mixed) == 1);
    CHECK(max(mixed) == 4);
    CHECK(count(mixed, 2) == 2);
    CHECK(contains(mixed, 3));
    CHECK(!contains(mixed, 9));
    const Find_Index three = find_index(mixed, 3);
    CHECK(three.found && three.index == 2);
    const Slice<const int> frozen = to_slice(mixed);
    Slice<int> editable = mixed;
    const Stack<int> &frozen_stack = mixed;
    const Slice<const int> view_const = frozen_stack;
    CHECK(frozen.size == 5 && frozen[0] == 4 && frozen[4] == 2);
    CHECK(editable.size == frozen.size && editable[0] == frozen[0] && editable[4] == frozen[4]);
    CHECK(view_const.size == frozen.size && view_const[0] == frozen[0]);
    sort(&mixed);
    CHECK(is_sorted(mixed));
    CHECK(mixed.items[0] == 1);
    CHECK(*get_top(&mixed) == 4);
    const auto descending = [](const int &left, const int &right) noexcept {
        return right < left;
    };
    stable_sort(&mixed, descending);
    CHECK(is_sorted(mixed, descending));
    CHECK(*get_top(&mixed) == 1);
    destroy(&mixed);
}
