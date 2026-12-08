#include <nostd/array.hpp>
#include <nostd/bit.hpp>
#include <nostd/compiler.hpp>
#include <nostd/mem/allocator.hpp>
#include <nostd/mem/common.hpp>
#include <nostd/slice.hpp>
#include <nostd/sort.hpp>
#include <nostd/string.hpp>
#include <nostd/string_view.hpp>

#include "check.hpp"

using namespace nostd;

namespace {

struct Record {
    s32 key   = 0;
    s32 index = 0;
};

[[nodiscard]] constexpr bool operator<(Record left, Record right) noexcept {
    if (left.key < right.key) return true;
    if (right.key < left.key) return false;
    return left.index < right.index;
}

[[nodiscard]] constexpr bool operator==(Record left, Record right) noexcept {
    return left.key == right.key && left.index == right.index;
}

[[nodiscard]] constexpr bool record_key_less(const Record &left, const Record &right) noexcept {
    return left.key < right.key;
}

[[nodiscard]] constexpr bool descending(const s32 &left, const s32 &right) noexcept {
    return right < left;
}

void *fail_allocate(Allocator_Mode, usize, usize, usize, void *, void *) noexcept {
    return nullptr;
}

[[nodiscard]] constexpr u64 next_u64(u64 *state) noexcept {
    u64 value = *state;
    value ^= value << 13;
    value ^= value >> 7;
    value ^= value << 17;
    *state = value;
    return value;
}

enum class Pattern : u8 {
    RANDOM,
    SORTED,
    REVERSED,
    EQUAL,
    ORGAN,
    SAWTOOTH,
    FEW,
};

void fill_pattern(s32 *data, usize size, Pattern pattern, u64 *state) noexcept {
    for (usize index = 0; index < size; index += 1) {
        const s32 at = static_cast<s32>(index);
        switch (pattern) {
            using enum Pattern;
            case RANDOM:
                data[index] = static_cast<s32>(next_u64(state) % 10007u) - 5000;
                break;
            case SORTED:
                data[index] = at;
                break;
            case REVERSED:
                data[index] = static_cast<s32>(size - index);
                break;
            case EQUAL:
                data[index] = 4;
                break;
            case ORGAN:
                data[index] = at < static_cast<s32>(size / 2) ? at : static_cast<s32>(size - index);
                break;
            case SAWTOOTH:
                data[index] = static_cast<s32>(index % 5);
                break;
            case FEW:
                data[index] = static_cast<s32>(index % 3) - 1;
                break;
        }
    }
    if (size > 2 && pattern == Pattern::RANDOM) {
        data[0]            = S32_MIN;
        data[size / 2]     = S32_MAX;
        data[size - 1]     = 0;
    }
}

template <typename Sort>
void check_against(const s32 *input, usize size, const s32 *expected, Sort sort) noexcept {
    Array<s32> actual{};
    init(&actual, size);
    resize(&actual, size);
    if (size > 0) copy(actual.data, input, size);
    sort(actual.data, actual.size);
    CHECK(is_sorted(actual.data, actual.size));
    CHECK(ranges_equal(actual.data, actual.size, expected, size));
    destroy(&actual);
}

void check_s32_pattern(const s32 *input, usize size) noexcept {
    Array<s32> by_heap{};
    init(&by_heap, size);
    resize(&by_heap, size);
    if (size > 0) copy(by_heap.data, input, size);
    heap_sort(by_heap.data, by_heap.size);

    Array<s32> by_intro{};
    init(&by_intro, size);
    resize(&by_intro, size);
    if (size > 0) copy(by_intro.data, input, size);
    intro_sort(by_intro.data, by_intro.size);
    CHECK(ranges_equal(by_heap.data, by_heap.size, by_intro.data, by_intro.size));

    if (size <= 2048) {
        check_against(input, size, by_heap.data, [](s32 *data, usize count) { insertion_sort(data, count); });
    }
    check_against(input, size, by_intro.data, [](s32 *data, usize count) { heap_sort(data, count); });
    check_against(input, size, by_heap.data, [](s32 *data, usize count) { quick_sort(data, count); });
    check_against(input, size, by_heap.data, [](s32 *data, usize count) { merge_sort(data, count); });
    check_against(input, size, by_heap.data, [](s32 *data, usize count) { intro_sort(data, count); });
    check_against(input, size, by_heap.data, [](s32 *data, usize count) { tim_sort(data, count); });
    check_against(input, size, by_heap.data, [](s32 *data, usize count) { sort(data, count); });
    check_against(input, size, by_heap.data, [](s32 *data, usize count) { stable_sort(data, count); });
    if (size >= 2) {
        check_against(input, size, by_heap.data, [](s32 *data, usize count) { radix_sort(data, count); });
    }

    destroy(&by_heap);
    destroy(&by_intro);
}

void check_descending(const s32 *input, usize size) noexcept {
    Array<s32> expected{};
    init(&expected, size);
    resize(&expected, size);
    if (size > 0) copy(expected.data, input, size);
    insertion_sort(expected.data, expected.size, descending);

    auto check = [&](auto sort) {
        Array<s32> actual{};
        init(&actual, size);
        resize(&actual, size);
        if (size > 0) copy(actual.data, input, size);
        sort(actual.data, actual.size);
        CHECK(is_sorted(actual.data, actual.size, descending));
        CHECK(ranges_equal(actual.data, actual.size, expected.data, expected.size));
        destroy(&actual);
    };
    check([](s32 *data, usize count) { insertion_sort(data, count, descending); });
    check([](s32 *data, usize count) { heap_sort(data, count, descending); });
    check([](s32 *data, usize count) { quick_sort(data, count, descending); });
    check([](s32 *data, usize count) { merge_sort(data, count, descending); });
    check([](s32 *data, usize count) { intro_sort(data, count, descending); });
    check([](s32 *data, usize count) { tim_sort(data, count, descending); });
    check([](s32 *data, usize count) { sort(data, count, descending); });
    check([](s32 *data, usize count) { stable_sort(data, count, descending); });
    destroy(&expected);
}

void check_stable(const Record *input, usize size) noexcept {
    Array<Record> expected{};
    init(&expected, size);
    resize(&expected, size);
    if (size > 0) copy(expected.data, input, size);
    insertion_sort(expected.data, expected.size, record_key_less);

    auto check = [&](auto sort) {
        Array<Record> actual{};
        init(&actual, size);
        resize(&actual, size);
        if (size > 0) copy(actual.data, input, size);
        sort(actual.data, actual.size);
        CHECK(ranges_equal(actual.data, actual.size, expected.data, expected.size));
        destroy(&actual);
    };
    check([](Record *data, usize count) { merge_sort(data, count, record_key_less); });
    check([](Record *data, usize count) { tim_sort(data, count, record_key_less); });
    check([](Record *data, usize count) { stable_sort(data, count, record_key_less); });
    destroy(&expected);
}

template <typename T>
void check_scalar(usize size, u64 seed) noexcept {
    Array<T> input{};
    init(&input, size);
    resize(&input, size);
    u64 state = seed;
    for (usize index = 0; index < size; index += 1) {
        const u64 bits = next_u64(&state);
        if constexpr (Is_Bool<T>) {
            input[index] = (bits & 1u) != 0;
        } else if constexpr (sizeof(T) == 1) {
            input[index] = bit_cast<T>(static_cast<u8>(bits));
        } else if constexpr (sizeof(T) == 2) {
            input[index] = bit_cast<T>(static_cast<u16>(bits));
        } else if constexpr (sizeof(T) == 4) {
            input[index] = bit_cast<T>(static_cast<u32>(bits));
        } else {
            input[index] = bit_cast<T>(bits);
        }
    }

    Array<T> expected{};
    init(&expected, size);
    resize(&expected, size);
    if (size > 0) copy(expected.data, input.data, size);
    heap_sort(expected.data, expected.size);

    Array<T> actual{};
    init(&actual, size);
    resize(&actual, size);
    if (size > 0) copy(actual.data, input.data, size);
    sort(actual.data, actual.size);
    CHECK(is_sorted(actual.data, actual.size));
    CHECK(ranges_equal(actual.data, actual.size, expected.data, expected.size));

    if (size > 0) copy(actual.data, input.data, size);
    if constexpr (Is_Radix_Sortable<T>) radix_sort(actual.data, actual.size);
    CHECK(is_sorted(actual.data, actual.size));
    CHECK(ranges_equal(actual.data, actual.size, expected.data, expected.size));

    destroy(&input);
    destroy(&expected);
    destroy(&actual);
}

constexpr bool in_place_sorts() noexcept {
    constexpr s32 original[] = {3, 1, 4, 1, 5, 9, 2, 6, 5, 3, 5};
    constexpr usize count    = sizeof(original) / sizeof(original[0]);
    s32 data[count]          = {};

    copy(data, original, count);
    insertion_sort(data, count);
    if (!is_sorted(data, count) || data[0] != 1 || data[count - 1] != 9) return false;

    copy(data, original, count);
    heap_sort(data, count);
    if (!is_sorted(data, count) || data[0] != 1 || data[count - 1] != 9) return false;

    copy(data, original, count);
    quick_sort(data, count);
    if (!is_sorted(data, count) || data[0] != 1 || data[count - 1] != 9) return false;

    copy(data, original, count);
    intro_sort(data, count);
    if (!is_sorted(data, count) || data[0] != 1 || data[count - 1] != 9) return false;

    copy(data, original, count);
    sort(data, count);
    if (!is_sorted(data, count) || data[0] != 1 || data[count - 1] != 9) return false;

    copy(data, original, count);
    insertion_sort(data, count, descending);
    if (!is_sorted(data, count, descending) || data[0] != 9 || data[count - 1] != 1) return false;

    copy(data, original, count);
    quick_sort(data, count, descending);
    if (!is_sorted(data, count, descending) || data[0] != 9) return false;

    u8 bytes[] = {3, 1, 0, 255, 2, 128, 7};
    counting_sort(bytes, 7);
    if (!is_sorted(bytes, 7) || bytes[0] != 0 || bytes[6] != 255) return false;

    s8 signed_bytes[] = {0, -1, 127, S8_MIN, 1};
    counting_sort(signed_bytes, 5);
    if (signed_bytes[0] != S8_MIN || signed_bytes[1] != -1 || signed_bytes[2] != 0) return false;
    if (signed_bytes[3] != 1 || signed_bytes[4] != 127) return false;

    if (!is_sorted(static_cast<const s32 *>(nullptr), 0)) return false;
    s32 one[] = {4};
    sort(one, 1);
    merge_sort(one, 0);
    tim_sort(one, 0);
    radix_sort(one, 0);
    stable_sort(one, 0);
    if (one[0] != 4) return false;

    s32 pair[] = {2, 1};
    stable_sort(pair, 2);
    if (pair[0] != 1 || pair[1] != 2) return false;

    f32 zeros[] = {0.0f, -0.0f};
    stable_sort(zeros, 2);
    if (bit_cast<u32>(zeros[0]) != 0u) return false;
    if (bit_cast<u32>(zeros[1]) != 0x80000000u) return false;

    s32 slice_data[] = {3, 1, 2};
    sort(create_slice(slice_data, 3));
    if (!is_sorted(create_slice(static_cast<const s32 *>(slice_data), 3))) return false;
    return true;
}

#if NOSTD_HAS_CONSTEXPR_ALLOCATION
constexpr bool allocating_sorts() noexcept {
    s32 original[80] = {};
    for (usize index = 0; index < 80; index += 1) {
        original[index] = static_cast<s32>((index * 37) % 50) - static_cast<s32>(index % 7);
    }
    s32 oracle[80] = {};
    copy(oracle, original, 80);
    insertion_sort(oracle, 80);

    s32 data[80] = {};
    copy(data, original, 80);
    merge_sort(data, 80);
    if (!ranges_equal(data, 80, oracle, 80)) return false;

    copy(data, original, 80);
    tim_sort(data, 80);
    if (!ranges_equal(data, 80, oracle, 80)) return false;

    copy(data, original, 80);
    stable_sort(data, 80);
    if (!ranges_equal(data, 80, oracle, 80)) return false;

    copy(data, original, 80);
    radix_sort(data, 80);
    if (!ranges_equal(data, 80, oracle, 80)) return false;

    u32 words[40] = {};
    for (usize index = 0; index < 40; index += 1) {
        words[index] = static_cast<u32>(index * 2654435761u);
    }
    u32 word_oracle[40] = {};
    copy(word_oracle, words, 40);
    insertion_sort(word_oracle, 40);
    radix_sort(words, 40);
    return ranges_equal(words, 40, word_oracle, 40);
}
#endif

} // namespace

void test_sort() {
    CHECK(in_place_sorts());
#if NOSTD_HAS_CONSTEXPR_ALLOCATION
    CHECK(allocating_sorts());
#endif

    constexpr usize sizes[] = {0, 1, 2, 15, 16, 17, 31, 32, 33, 255, 256, 257, 1000, 100000};
    constexpr Pattern patterns[] = {
            Pattern::RANDOM,
            Pattern::SORTED,
            Pattern::REVERSED,
            Pattern::EQUAL,
            Pattern::ORGAN,
            Pattern::SAWTOOTH,
            Pattern::FEW,
    };
    u64 state = 0x123456789abcdefull;
    for (usize size : sizes) {
        for (Pattern pattern : patterns) {
            Array<s32> input{};
            init(&input, size);
            resize(&input, size);
            fill_pattern(input.data, input.size, pattern, &state);
            check_s32_pattern(input.data, input.size);
            destroy(&input);
        }
    }

    s32 mixed[] = {9, 8, 7, 1, 1, 2, 2, 0, -3, 4, 4, 9, -1, 8, 3};
    check_descending(mixed, sizeof(mixed) / sizeof(mixed[0]));

    Record crafted[130] = {};
    for (usize index = 0; index < 90; index += 1) {
        crafted[index] = {.key = static_cast<s32>(index), .index = static_cast<s32>(index)};
    }
    for (usize index = 0; index < 40; index += 1) {
        crafted[90 + index] = {.key = static_cast<s32>(index * 2), .index = static_cast<s32>(90 + index)};
    }
    check_stable(crafted, 130);

    Record low_then_high[130] = {};
    for (usize index = 0; index < 40; index += 1) {
        low_then_high[index] = {.key = static_cast<s32>(index * 2), .index = static_cast<s32>(index)};
    }
    for (usize index = 0; index < 90; index += 1) {
        low_then_high[40 + index] = {.key = static_cast<s32>(index), .index = static_cast<s32>(40 + index)};
    }
    check_stable(low_then_high, 130);

    Record many[400] = {};
    u64 record_state = 0xdecafbadc0ffeull;
    for (usize index = 0; index < 400; index += 1) {
        const s32 key = static_cast<s32>(next_u64(&record_state) % 23u) - 4;
        many[index]   = {.key = key, .index = static_cast<s32>(index)};
        if (index % 17 == 0 && index + 20 < 400) {
            for (usize step = 0; step < 20; step += 1) {
                many[index + step] = {.key = static_cast<s32>(20 - step), .index = static_cast<s32>(index + step)};
            }
        }
    }
    check_stable(many, 400);

    Record ordered[64] = {};
    for (usize index = 0; index < 64; index += 1) {
        ordered[index] = {.key = static_cast<s32>(63 - (index % 8)), .index = static_cast<s32>(index)};
    }
    sort(ordered, 64);
    CHECK(is_sorted(ordered, 64));
    for (usize index = 1; index < 64; index += 1) {
        if (ordered[index].key != ordered[index - 1].key) continue;
        CHECK(ordered[index - 1].index < ordered[index].index);
    }

    constexpr usize scalar_sizes[] = {0, 1, 17, 64, 300, 1000};
    for (usize size : scalar_sizes) {
        check_scalar<u8>(size, 0x1111u);
        check_scalar<s8>(size, 0x2222u);
        check_scalar<u16>(size, 0x3333u);
        check_scalar<s16>(size, 0x4444u);
        check_scalar<u32>(size, 0x5555u);
        check_scalar<u64>(size, 0x6666u);
        check_scalar<s64>(size, 0x7777u);
        check_scalar<char>(size, 0x8888u);
        check_scalar<bool>(size, 0x9999u);
    }
    check_scalar<u8>(100000, 0xaaaa);
    check_scalar<u64>(100000, 0xbbbb);
    check_scalar<s64>(100000, 0xcccc);

    s8 extremes[] = {S8_MAX, S8_MIN, 0, -1, 1};
    counting_sort(extremes, 5);
    CHECK(extremes[0] == S8_MIN);
    CHECK(extremes[1] == -1);
    CHECK(extremes[2] == 0);
    CHECK(extremes[3] == 1);
    CHECK(extremes[4] == S8_MAX);

    char16 units[] = {char16{0x0100}, char16{0x00FF}, char16{0}, char16{0xFFFF}, char16{0x0100}};
    radix_sort(units, 5);
    CHECK(is_sorted(units, 5));
    CHECK(units[0] == char16{0});
    CHECK(units[4] == char16{0xFFFF});

    enum class Rank : s8 {
        LOW    = -5,
        MID    = 0,
        HIGH   = 2,
        HIGHER = 9,
    };
    Rank ranks[] = {Rank::HIGH, Rank::LOW, Rank::HIGHER, Rank::MID, Rank::LOW};
    radix_sort(ranks, 5);
    CHECK(ranks[0] == Rank::LOW);
    CHECK(ranks[1] == Rank::LOW);
    CHECK(ranks[2] == Rank::MID);
    CHECK(ranks[3] == Rank::HIGH);
    CHECK(ranks[4] == Rank::HIGHER);
    Rank unsorted[] = {Rank::HIGH, Rank::LOW, Rank::MID};
    sort(unsorted, 3, [](Rank left, Rank right) { return static_cast<s8>(left) < static_cast<s8>(right); });
    CHECK(unsorted[0] == Rank::LOW);
    CHECK(unsorted[2] == Rank::HIGH);

    const f32 negative_nan = bit_cast<f32>(0xFFC00001u);
    const f32 positive_nan = bit_cast<f32>(0x7FC00001u);
    f32 floats[] = {positive_nan, 1.0f, bit_cast<f32>(0xFF800000u), -0.0f, 0.0f, negative_nan, bit_cast<f32>(0x7F800000u), -2.0f};
    radix_sort(floats, 8);
    CHECK(bit_cast<u32>(floats[0]) == bit_cast<u32>(negative_nan));
    CHECK(bit_cast<u32>(floats[1]) == 0xFF800000u);
    CHECK(floats[2] == -2.0f);
    CHECK(bit_cast<u32>(floats[3]) == 0x80000000u);
    CHECK(bit_cast<u32>(floats[4]) == 0u);
    CHECK(floats[5] == 1.0f);
    CHECK(bit_cast<u32>(floats[6]) == 0x7F800000u);
    CHECK(bit_cast<u32>(floats[7]) == bit_cast<u32>(positive_nan));

    f32 finite[1000] = {};
    for (usize index = 0; index < 1000; index += 1) {
        finite[index] = static_cast<f32>(static_cast<s32>(index * 17 % 1000) - 500);
    }
    f32 finite_oracle[1000] = {};
    copy(finite_oracle, finite, 1000);
    heap_sort(finite_oracle, 1000);
    radix_sort(finite, 1000);
    CHECK(is_sorted(finite, 1000));
    CHECK(ranges_equal(finite, 1000, finite_oracle, 1000));

    f64 wide[] = {-0.0, 0.0, -1.0e300, 1.0e300, 0.0, bit_cast<f64>(0x7FF0000000000000ull)};
    const u64 signaling_nan = 0xFFF0000000000001ull;
    copy_memory(wide + 4, &signaling_nan, sizeof(signaling_nan));
    radix_sort(wide, 6);
    CHECK(bit_cast<u64>(wide[0]) == signaling_nan);
    CHECK(wide[1] == -1.0e300);
    CHECK(bit_cast<u64>(wide[2]) == 0x8000000000000000ull);
    CHECK(bit_cast<u64>(wide[3]) == 0ull);
    CHECK(wide[4] == 1.0e300);
    CHECK(bit_cast<u64>(wide[5]) == 0x7FF0000000000000ull);

    f32 kept[] = {0.0f, -0.0f, 1.0f, -1.0f};
    stable_sort(kept, 4);
    CHECK(kept[0] == -1.0f);
    CHECK(bit_cast<u32>(kept[1]) == 0u);
    CHECK(bit_cast<u32>(kept[2]) == 0x80000000u);
    CHECK(kept[3] == 1.0f);

    s32 fallback[300] = {};
    u64 fallback_state = 1;
    for (usize index = 0; index < 300; index += 1) {
        fallback[index] = static_cast<s32>(next_u64(&fallback_state));
    }
    s32 fallback_oracle[300] = {};
    copy(fallback_oracle, fallback, 300);
    heap_sort(fallback_oracle, 300);
    Allocator failing = {.proc = fail_allocate, .data = nullptr};
    sort(fallback, 300, failing);
    CHECK(is_sorted(fallback, 300));
    CHECK(ranges_equal(fallback, 300, fallback_oracle, 300));

    s32 raw[] = {4, 1, 3, 2, 2};
    Array<s32> array = create_array(create_slice(static_cast<const s32 *>(raw), 5));
    sort(&array);
    CHECK(is_sorted(array));
    CHECK(array[0] == 1);
    CHECK(array[4] == 4);
    stable_sort(&array, descending);
    CHECK(is_sorted(array, descending));
    CHECK(array[0] == 4);
    destroy(&array);

    Static_Array<s32, 8> fixed{};
    append(&fixed, s32{3});
    append(&fixed, s32{1});
    append(&fixed, s32{2});
    sort(&fixed);
    CHECK(is_sorted(fixed));
    CHECK(fixed[0] == 1 && fixed[2] == 3);

    s32 view_data[] = {5, 1, 4, 2};
    sort(create_slice(view_data, 4));
    CHECK(is_sorted(create_slice(static_cast<const s32 *>(view_data), 4)));
    stable_sort(create_slice(view_data, 4), descending);
    CHECK(is_sorted(create_slice(view_data, 4), descending));

    Static_String<8> text{};
    append(&text, "cba");
    sort(&text);
    CHECK(text == "abc");
    CHECK(is_sorted(text));

    String owned = create_string("zyx");
    stable_sort(&owned);
    CHECK(owned == "xyz");
    CHECK(is_sorted(owned));
    destroy(&owned);

    CHECK(is_sorted(String_View{"abc"}));
    CHECK(!is_sorted(String_View{"ba"}));
    CHECK(is_sorted(String_View{"cba"}, [](char left, char right) { return right < left; }));
}
