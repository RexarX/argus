#include <nostd/format.hpp>
#include <nostd/hash.hpp>
#include <nostd/mem/arena.hpp>
#include <nostd/mem/bump.hpp>
#include <nostd/mem/temporary_storage.hpp>
#include <nostd/queue.hpp>
#include <nostd/string_view.hpp>

#include "check.hpp"

using namespace nostd;

namespace {

constexpr int comptime_queue() noexcept {
    Queue<int> values{};
    for (int item = 1; item <= 8; item += 1) {
        push(&values, item);
    }
    if (values.size != 8 || values.capacity != QUEUE_MIN_CAPACITY || values.head != 0) return 0;
    if (pop(&values) != 1 || pop(&values) != 2 || pop(&values) != 3) return 0;
    push(&values, *get_first(&values));
    push(&values, 5);
    push(&values, 6);
    if (values.size != 8 || values.head == 0) return 0;
    if (min(values) != 4 || max(values) != 8 || count(values, 4) != 2) return 0;
    if (!contains(values, 7) || contains(values, 1) || is_sorted(values)) return 0;
    const Find_Index seven = find_index(values, 7);
    if (!seven.found || seven.index != 3 || values[seven.index] != 7 || try_get(values, values.size) != nullptr) return 0;
    const u64 wrapped_hash = hash(values);
    const int front        = *get_first(&values);
    const Slice<int> linear = to_slice(&values);
    if (values.head != 0 || linear.size != 8 || linear[0] != front || hash(values) != wrapped_hash) return 0;

    constexpr int wrapped[] = {4, 5, 6, 7, 8, 4, 5, 6};
    if (hash(values) != hash_range(wrapped, 8)) return 0;
    push(&values, 9);
    if (values.capacity != QUEUE_MIN_CAPACITY * 2) return 0;
    constexpr int grown[] = {4, 5, 6, 7, 8, 4, 5, 6, 9};
    if (hash(values) != hash_range(grown, 9)) return 0;
    if (pop(&values) != 4 || *get_last(&values) != 9) return 0;
    shrink_to_fit(&values);
    constexpr int shrunk[] = {5, 6, 7, 8, 4, 5, 6, 9};
    if (values.capacity != values.size || values.head != 0 || hash(values) != hash_range(shrunk, 8)) return 0;
    const Queue_Pop_Result<int> next = try_pop(&values);
    if (!next.popped || next.value != 5) return 0;

    clear(&values);
    const Queue_Pop_Result<int> empty = try_pop(&values);
    if (empty.popped || values.size != 0) return 0;
    shrink_to_fit(&values);
    if (values.data != nullptr || values.capacity != 0 || values.head != 0) return 0;
    if (!is_empty(values) || values.head != 0) return 0;
    if (!is_sorted(values)) return 0;

    Queue<int> mixed{};
    for (int item = 1; item <= 8; item += 1) {
        push(&mixed, item);
    }
    if (pop(&mixed) != 1 || pop(&mixed) != 2 || pop(&mixed) != 3) return 0;
    push(&mixed, 0);
    push(&mixed, 9);
    push(&mixed, 4);
    if (mixed.head == 0 || is_sorted(mixed)) return 0;
    constexpr int logical[] = {4, 5, 6, 7, 8, 0, 9, 4};
    if (hash(mixed) != hash_range(logical, 8)) return 0;
    const int mixed_front = *get_first(&mixed);
    Slice<int> mixed_view = mixed;
    if (mixed.head != 0 || mixed_view.size != 8 || mixed_view[0] != mixed_front) return 0;
    if (hash(mixed) != hash_range(logical, 8)) return 0;
    sort(&mixed);
    constexpr int sorted[] = {0, 4, 4, 5, 6, 7, 8, 9};
    if (mixed.head != 0 || !is_sorted(mixed) || hash(mixed) != hash_range(sorted, 8)) return 0;
    destroy(&mixed);

    destroy(&values);
    return 1;
}

} // namespace

void test_queue() {
    CHECK(comptime_queue() == 1);
    Queue<int> values{};
    CHECK(is_empty(values));
    CHECK(get_first(&values) == nullptr);
    CHECK(get_last(&values) == nullptr);
    CHECK(to_string_view(format<64>("%", values)) == "[]");
    CHECK(hash(values) == hash_range(static_cast<const int *>(nullptr), 0));

    for (int item = 1; item <= 8; item += 1) {
        push(&values, item);
    }
    CHECK(values.size == 8);
    CHECK(values.capacity == QUEUE_MIN_CAPACITY);
    CHECK(is_valid(values.allocator));
    CHECK(pop(&values) == 1);
    CHECK(pop(&values) == 2);
    CHECK(pop(&values) == 3);
    CHECK(values.head == 3);
    push(&values, *get_first(&values));
    push(&values, 5);
    push(&values, 6);
    CHECK(values.size == 8);
    CHECK(values.head != 0);
    CHECK(*get_first(&values) == 4);
    CHECK(*get_last(&values) == 6);
    CHECK(min(values) == 4);
    CHECK(max(values) == 8);
    CHECK(count(values, 4) == 2);
    CHECK(contains(values, 7));
    CHECK(!contains(values, 1));
    CHECK(!is_sorted(values));
    const Find_Index seven = find_index(values, 7);
    CHECK(seven.found && seven.index == 3 && values[seven.index] == 7);
    CHECK(try_get(&values, seven.index) != nullptr && *try_get(&values, seven.index) == 7);
    CHECK(try_get(values, values.size) == nullptr);
    const u64 wrapped_hash = hash(values);
    const int front        = *get_first(&values);
    const Slice<int> linear = to_slice(&values);
    CHECK(values.head == 0);
    CHECK(linear.size == values.size && linear[0] == front);
    CHECK(hash(values) == wrapped_hash);

    constexpr int wrapped[] = {4, 5, 6, 7, 8, 4, 5, 6};
    CHECK(hash(values) == hash_range(wrapped, 8));
    CHECK(to_string_view(format<64>("%", values)) == "[4, 5, 6, 7, 8, 4, 5, 6]");

    Queue<s64> same_order{};
    for (s64 item : wrapped) {
        push(&same_order, item);
    }
    CHECK(values == same_order);
    push(&values, 9);
    CHECK(values.capacity == QUEUE_MIN_CAPACITY * 2);
    CHECK(values != same_order);
    constexpr int grown[] = {4, 5, 6, 7, 8, 4, 5, 6, 9};
    CHECK(hash(values) == hash_range(grown, 9));
    CHECK(to_string_view(format<64>("%", values)) == "[4, 5, 6, 7, 8, 4, 5, 6, 9]");
    CHECK(pop(&values) == 4);
    CHECK(*get_last(&values) == 9);
    destroy(&same_order);

    Queue<int> shifted{};
    for (int item = 7; item <= 9; item += 1) {
        push(&shifted, item);
    }
    for (int item = 1; item <= 5; item += 1) {
        push(&shifted, item);
    }
    CHECK(pop(&shifted) == 7);
    CHECK(pop(&shifted) == 8);
    CHECK(pop(&shifted) == 9);
    Queue<int> plain{};
    for (int item = 1; item <= 5; item += 1) {
        push(&plain, item);
    }
    CHECK(shifted == plain);
    CHECK(hash(shifted) == hash(plain));
    CHECK(shifted.head != plain.head);
    destroy(&shifted);
    destroy(&plain);

    Queue<u8> bytes{};
    for (u8 item = 1; item <= 8; item += 1) {
        push(&bytes, item);
    }
    CHECK(pop(&bytes) == 1);
    CHECK(pop(&bytes) == 2);
    push(&bytes, u8{9});
    push(&bytes, u8{10});
    constexpr u8 byte_order[] = {3, 4, 5, 6, 7, 8, 9, 10};
    CHECK(hash(bytes) == hash_range(byte_order, 8));
    CHECK(to_string_view(format<64>("%", bytes)) == "[3, 4, 5, 6, 7, 8, 9, 10]");
    destroy(&bytes);

    clear(&values);
    CHECK(is_empty(values));
    CHECK(values.head == 0);
    CHECK(values.capacity > 0);
    destroy(&values);
    CHECK(values.data == nullptr);

    Arena arena{};
    Arena_Options options{};
    options.initial_capacity = 4096;
    init(&arena, options);
    Queue<int> from_arena{};
    init_with_allocator(&from_arena, to_allocator(&arena));
    push(&from_arena, 11);
    push(&from_arena, *get_first(&from_arena));
    CHECK(pop(&from_arena) == 11);
    CHECK(pop(&from_arena) == 11);
    destroy(&from_arena);
    destroy(&arena);

    Arena fixed{};
    Arena_Options fixed_options{};
    fixed_options.initial_capacity = 64;
    fixed_options.max_capacity     = 64;
    fixed_options.growth           = Arena_Growth::FIXED;
    init(&fixed, fixed_options);
    Queue<int> tight{};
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

    Queue<int> fitted{};
    for (int item = 1; item <= 8; item += 1) {
        push(&fitted, item);
    }
    for (int item = 1; item <= 3; item += 1) {
        CHECK(pop(&fitted) == item);
    }
    for (int item = 9; item <= 12; item += 1) {
        push(&fitted, item);
    }
    CHECK(pop(&fitted) == 4);
    CHECK(fitted.capacity > fitted.size);
    CHECK(fitted.head != 0);
    constexpr int fitted_order[] = {5, 6, 7, 8, 9, 10, 11, 12};
    CHECK(hash(fitted) == hash_range(fitted_order, 8));
    shrink_to_fit(&fitted);
    CHECK(fitted.capacity == 8);
    CHECK(fitted.head == 0);
    CHECK(hash(fitted) == hash_range(fitted_order, 8));
    clear(&fitted);
    shrink_to_fit(&fitted);
    CHECK(fitted.data == nullptr);
    CHECK(fitted.capacity == 0);
    push(&fitted, 7);
    CHECK(pop(&fitted) == 7);
    destroy(&fitted);

    alignas(int) u8 blocked_storage[sizeof(int) * 5];
    Bump blocked_bump{};
    init(&blocked_bump, blocked_storage, sizeof(blocked_storage));
    Queue<int> blocked{};
    init_with_allocator(&blocked, to_allocator(&blocked_bump));
    CHECK(try_reserve(&blocked, 4));
    push(&blocked, 1);
    push(&blocked, 2);
    CHECK(allocate_array<int>(to_allocator(&blocked_bump), 1) != nullptr);
    int *blocked_data = blocked.data;
    CHECK(!try_shrink_to_fit(&blocked));
    CHECK(blocked.data == blocked_data);
    CHECK(blocked.capacity == 4);
    CHECK(blocked.size == 2);
    CHECK(blocked.head == 0);
    CHECK(pop(&blocked) == 1);
    CHECK(pop(&blocked) == 2);
    destroy(&blocked);

    {
        NOSTD_TEMPORARY_SCOPE();
        NOSTD_PUSH_ALLOCATOR(get_temporary_allocator());
        Queue<int> temporary{};
        push(&temporary, 8);
        CHECK(*get_first(&temporary) == 8);
        CHECK(temporary.capacity == QUEUE_MIN_CAPACITY);
        destroy(&temporary);
    }
    destroy_temporary_storage();

    Queue<int> mixed{};
    for (int item = 1; item <= 8; item += 1) {
        push(&mixed, item);
    }
    CHECK(pop(&mixed) == 1);
    CHECK(pop(&mixed) == 2);
    CHECK(pop(&mixed) == 3);
    push(&mixed, 0);
    push(&mixed, 9);
    push(&mixed, 4);
    CHECK(mixed.head != 0);
    CHECK(!is_sorted(mixed));
    constexpr int logical[] = {4, 5, 6, 7, 8, 0, 9, 4};
    CHECK(hash(mixed) == hash_range(logical, 8));
    const int mixed_front = *get_first(&mixed);
    Slice<int> mixed_view = mixed;
    CHECK(mixed.head == 0);
    CHECK(mixed_view.size == mixed.size && mixed_view[0] == mixed_front);
    CHECK(hash(mixed) == hash_range(logical, 8));
    sort(&mixed);
    CHECK(mixed.head == 0);
    CHECK(is_sorted(mixed));
    constexpr int sorted[] = {0, 4, 4, 5, 6, 7, 8, 9};
    CHECK(hash(mixed) == hash_range(sorted, 8));
    const auto descending = [](const int &left, const int &right) noexcept {
        return right < left;
    };
    stable_sort(&mixed, descending);
    CHECK(is_sorted(mixed, descending));
    CHECK(pop(&mixed) == 9);
    destroy(&mixed);
}
