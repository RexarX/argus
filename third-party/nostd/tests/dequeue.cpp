#include <nostd/format.hpp>
#include <nostd/hash.hpp>
#include <nostd/mem/arena.hpp>
#include <nostd/mem/bump.hpp>
#include <nostd/mem/temporary_storage.hpp>
#include <nostd/dequeue.hpp>
#include <nostd/string_view.hpp>

#include "check.hpp"

using namespace nostd;

namespace {

constexpr int comptime_dequeue() noexcept {
    Dequeue<int> values{};
    for (int item = 1; item <= 8; item += 1) {
        push_last(&values, item);
    }
    if (values.size != 8 || values.capacity != DEQUEUE_MIN_CAPACITY) return 0;
    if (try_get(&values, 0) == nullptr || *try_get(&values, 0) != 1 || try_get(values, values.size) != nullptr) return 0;
    const Dequeue_Pop_Result<int> last = try_pop_last(&values);
    if (!last.popped || last.value != 8 || values.size != 7) return 0;
    push_last(&values, 8);
    if (pop_last(&values) != 8 || pop_last(&values) != 7 || pop_last(&values) != 6) return 0;
    push_first(&values, 0);
    push_first(&values, *get_first(&values));
    push_first(&values, -2);
    if (values.size != 8 || values.head == 0) return 0;
    if (values[0] != -2 || values[7] != 5) return 0;

    constexpr int wrapped[] = {-2, 0, 0, 1, 2, 3, 4, 5};
    if (hash(values) != hash_range(wrapped, 8)) return 0;
    if (min(values) != -2 || max(values) != 5 || count(values, 0) != 2) return 0;
    if (!contains(values, 4) || !is_sorted(values)) return 0;
    const Find_Index four = find_index(values, 4);
    const u64 wrapped_hash = hash(values);
    const int front        = values[0];
    const Slice<int> linear = to_slice(&values);
    if (!four.found || values[four.index] != 4 || values.head != 0) return 0;
    if (linear.size != 8 || linear[0] != front || hash(values) != wrapped_hash) return 0;
    push_first(&values, -3);
    if (values.capacity != DEQUEUE_MIN_CAPACITY * 2 || values[0] != -3) return 0;
    shrink_to_fit(&values);
    if (values.capacity != values.size || values.head != 0 || values[0] != -3) return 0;
    if (pop_last(&values) != 5 || pop_first(&values) != -3) return 0;

    clear(&values);
    if (!is_empty(values) || values.head != 0) return 0;
    const Dequeue_Pop_Result<int> empty_first = try_pop_first(&values);
    const Dequeue_Pop_Result<int> empty_last  = try_pop_last(&values);
    if (empty_first.popped || empty_last.popped || !is_empty(values)) return 0;
    if (!is_sorted(values)) return 0;

    Dequeue<int> mixed{};
    for (int item = 1; item <= 8; item += 1) {
        push_last(&mixed, item);
    }
    if (pop_first(&mixed) != 1 || pop_first(&mixed) != 2 || pop_first(&mixed) != 3) return 0;
    push_last(&mixed, 0);
    push_last(&mixed, 9);
    push_last(&mixed, 4);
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

void test_dequeue() {
    CHECK(comptime_dequeue() == 1);
    Dequeue<int> values{};
    CHECK(is_empty(values));
    CHECK(get_first(&values) == nullptr);
    CHECK(get_last(&values) == nullptr);
    CHECK(to_string_view(format<64>("%", values)) == "[]");
    CHECK(hash(values) == hash_range(static_cast<const int *>(nullptr), 0));

    for (int item = 1; item <= 8; item += 1) {
        push_last(&values, item);
    }
    CHECK(values.size == 8);
    CHECK(values.capacity == DEQUEUE_MIN_CAPACITY);
    CHECK(is_valid(values.allocator));
    CHECK(pop_last(&values) == 8);
    CHECK(pop_last(&values) == 7);
    CHECK(pop_last(&values) == 6);
    push_first(&values, *get_last(&values));
    push_first(&values, 0);
    push_first(&values, -2);
    CHECK(values.size == 8);
    CHECK(values.head != 0);
    CHECK(values[0] == -2);
    CHECK(values[1] == 0);
    CHECK(values[2] == 5);
    CHECK(values[7] == 5);
    CHECK(*get_first(&values) == -2);
    CHECK(*get_last(&values) == 5);

    constexpr int wrapped[] = {-2, 0, 5, 1, 2, 3, 4, 5};
    CHECK(hash(values) == hash_range(wrapped, 8));
    CHECK(to_string_view(format<64>("%", values)) == "[-2, 0, 5, 1, 2, 3, 4, 5]");
    CHECK(min(values) == -2);
    CHECK(max(values) == 5);
    CHECK(count(values, 5) == 2);
    CHECK(contains(values, 3));
    CHECK(!contains(values, 9));
    CHECK(!is_sorted(values));
    const Find_Index three = find_index(values, 3);
    CHECK(three.found && three.index == 5 && values[three.index] == 3);
    const u64 wrapped_hash  = hash(values);
    const int wrapped_front = values[0];
    const Slice<int> linear = to_slice(&values);
    CHECK(values.head == 0);
    CHECK(linear.size == values.size && linear[0] == wrapped_front);
    CHECK(hash(values) == wrapped_hash);

    push_first(&values, values[0]);
    CHECK(values.capacity == DEQUEUE_MIN_CAPACITY * 2);
    CHECK(values[0] == -2);
    CHECK(values[1] == -2);
    constexpr int grown[] = {-2, -2, 0, 5, 1, 2, 3, 4, 5};
    CHECK(hash(values) == hash_range(grown, 9));
    CHECK(pop_last(&values) == 5);
    CHECK(pop_first(&values) == -2);
    destroy(&values);

    Dequeue<int> front{};
    Dequeue<s64> back{};
    for (int item = 1; item <= 4; item += 1) {
        push_last(&front, item);
        push_first(&back, s64{5 - item});
    }
    CHECK(front == back);
    CHECK(hash(front) == hash(back));
    CHECK(back.head != 0);
    push_last(&back, s64{9});
    CHECK(front != back);
    destroy(&front);
    destroy(&back);

    Dequeue<int> tight_growth{};
    for (int item = 0; item < 8; item += 1) {
       push_last(&tight_growth, item);
    }
    for (int item = 0; item < 3; item += 1) {
        CHECK(pop_first(&tight_growth) == item);
    }
    for (int item = 8; item < 11; item += 1) {
        push_last(&tight_growth, item);
    }

    CHECK(tight_growth.size == 8);
    CHECK(tight_growth.head != 0);
    CHECK(try_reserve(&tight_growth, 9));
    CHECK(tight_growth.capacity == 9);
    CHECK(tight_growth.head == 0);
    constexpr int tight_order[] = {3, 4, 5, 6, 7, 8, 9, 10};
    CHECK(hash(tight_growth) == hash_range(tight_order, 8));
    for (usize index = 0; index < 8; index += 1) {
        CHECK(tight_growth[index] == tight_order[index]);
    }
    destroy(&tight_growth);

    Dequeue<u8> bytes{};
    for (u8 item = 1; item <= 6; item += 1) {
        push_last(&bytes, item);
    }
    CHECK(pop_first(&bytes) == 1);
    push_first(&bytes, u8{9});
    constexpr u8 byte_order[] = {9, 2, 3, 4, 5, 6};
    CHECK(hash(bytes) == hash_range(byte_order, 6));
    CHECK(to_string_view(format<32>("%", bytes)) == "[9, 2, 3, 4, 5, 6]");
    destroy(&bytes);

    Arena arena{};
    Arena_Options options{};
    options.initial_capacity = 4096;
    init(&arena, options);
    Dequeue<int> from_arena{};
    init_with_allocator(&from_arena, to_allocator(&arena));
    push_last(&from_arena, 11);
    push_first(&from_arena, *get_last(&from_arena));
    CHECK(from_arena[0] == 11 && from_arena[1] == 11);
    destroy(&from_arena);
    destroy(&arena);

    Arena fixed{};
    Arena_Options fixed_options{};
    fixed_options.initial_capacity = 64;
    fixed_options.max_capacity     = 64;
    fixed_options.growth           = Arena_Growth::FIXED;
    init(&fixed, fixed_options);
    Dequeue<int> tight{};
    init_with_allocator(&tight, to_allocator(&fixed));
    CHECK(try_reserve(&tight, 2));
    int *kept = tight.data;
    CHECK(!try_reserve(&tight, 64));
    CHECK(tight.data == kept);
    CHECK(tight.capacity == 2);
    destroy(&tight);
    destroy(&fixed);

    Arena fit_arena{};
    Arena_Options fit_options{};
    fit_options.initial_capacity = 4096;
    init(&fit_arena, fit_options);
    Dequeue<int> fitted{};
    init(&fitted, 16, to_allocator(&fit_arena));
    for (int item = 0; item < 16; item += 1) {
        push_last(&fitted, item);
    }
    for (int item = 0; item < 4; item += 1) {
        CHECK(pop_first(&fitted) == item);
    }
    push_last(&fitted, 16);
    push_last(&fitted, 17);
    CHECK(fitted.capacity == 16);
    CHECK(fitted.size == 14);
    CHECK(fitted.head != 0);
    int order[16] = {};
    const usize count = fitted.size;
    for (usize index = 0; index < count; index += 1) {
        order[index] = fitted[index];
    }
    int *fitted_data = fitted.data;
    shrink_to_fit(&fitted);
    CHECK(fitted.data == fitted_data);
    CHECK(fitted.capacity == count);
    CHECK(fitted.head == 0);
    for (usize index = 0; index < count; index += 1) {
        CHECK(fitted[index] == order[index]);
    }
    clear(&fitted);
    shrink_to_fit(&fitted);
    CHECK(fitted.data == nullptr);
    CHECK(fitted.capacity == 0);
    push_first(&fitted, 4);
    CHECK(fitted[0] == 4);
    destroy(&fitted);
    destroy(&fit_arena);

    alignas(int) u8 blocked_storage[sizeof(int) * 5];
    Bump blocked_bump{};
    init(&blocked_bump, blocked_storage, sizeof(blocked_storage));
    Dequeue<int> blocked{};
    init_with_allocator(&blocked, to_allocator(&blocked_bump));
    CHECK(try_reserve(&blocked, 4));
    for (int item = 1; item <= 4; item += 1) {
        push_last(&blocked, item);
    }
    CHECK(pop_first(&blocked) == 1);
    CHECK(allocate_array<int>(to_allocator(&blocked_bump), 1) != nullptr);
    int *blocked_data = blocked.data;
    CHECK(!try_shrink_to_fit(&blocked));
    CHECK(blocked.data == blocked_data);
    CHECK(blocked.capacity == 4);
    CHECK(blocked.size == 3);
    CHECK(blocked.head == 0);
    CHECK(blocked[0] == 2 && blocked[1] == 3 && blocked[2] == 4);
    destroy(&blocked);

    {
        NOSTD_TEMPORARY_SCOPE();
        NOSTD_PUSH_ALLOCATOR(get_temporary_allocator());
        Dequeue<int> temporary{};
        push_first(&temporary, 8);
        CHECK(temporary[0] == 8);
        CHECK(temporary.capacity == DEQUEUE_MIN_CAPACITY);
        destroy(&temporary);
    }
    destroy_temporary_storage();

    Dequeue<int> mixed{};
    for (int item = 1; item <= 8; item += 1) {
        push_last(&mixed, item);
    }
    CHECK(pop_first(&mixed) == 1);
    CHECK(pop_first(&mixed) == 2);
    CHECK(pop_first(&mixed) == 3);
    push_last(&mixed, 0);
    push_last(&mixed, 9);
    push_last(&mixed, 4);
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
    CHECK(pop_first(&mixed) == 9);
    destroy(&mixed);
}
