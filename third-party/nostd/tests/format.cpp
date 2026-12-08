#include <nostd/array.hpp>
#include <nostd/mem/aligned_alloc.hpp>
#include <nostd/mem/temporary_storage.hpp>
#include <nostd/string.hpp>
#include <nostd/string_view.hpp>

#include <nostd/assert.hpp>
#include <nostd/bit.hpp>
#include <nostd/floats.hpp>
#include <nostd/format.hpp>
#include <nostd/types.hpp>

#include <charconv>
#include <cstring>
#include <stdio.h>

#include "check.hpp"

using namespace nostd;

namespace sample {

struct Vec2 {
    s32 x = 0;
    s32 y = 0;
};

template <typename Char>
inline void format_one(Basic_Format_Buffer<Char> *buffer, const Vec2 &value) noexcept {
    format_to(buffer, "(%, %)", value.x, value.y);
}

} // namespace sample

bool ignore_assertion(
        const char *,
        usize,
        const char *,
        usize,
        const Source_Code_Location &) noexcept {
    return false;
}

constexpr bool placeholders_cover_the_tracked_arguments() noexcept {
    char text[160] = {};
    usize size     = 0;
    for (usize index = 0; index < 64; index += 1) {
        text[size] = '%';
        size += 1;
        if (index + 1 < 64) {
            text[size] = ' ';
            size += 1;
        }
    }
    return check_format(text, size, 65).error == Format_Error::NONE;
}

constexpr bool format_checks_work() noexcept {
    if (check_format("%%", 2, 0).error != Format_Error::NONE) return false;
    if (check_format("%2 %1", 5, 2).error != Format_Error::NONE) return false;
    if (check_format("%00", 3, 0).error != Format_Error::NONE) return false;
    if (check_format("%01", 3, 1).error != Format_Error::NONE) return false;
    if (check_format("%d", 2, 1).error != Format_Error::INVALID_DIRECTIVE) return false;
    if (check_format("%99999999999999999999", sizeof("%99999999999999999999") - 1, 1).error != Format_Error::INDEX_OUT_OF_RANGE) {
        return false;
    }
    if (!placeholders_cover_the_tracked_arguments()) return false;
    if (format<4>("abcdef").error != Format_Error::TRUNCATED) return false;
    if (format<4>("abcdef").dropped != 3) return false;
    if (format("%", 1).error != Format_Error::NONE) return false;
    if (format("%", 1).allocated != nullptr) return false;
    if (format("%", 1).size != 1) return false;
    if (format("%", 1).data[1] != '\0') return false;
    const auto one = float_to_decimal(1.0);
    if (one.digits != 1 || one.count != 1 || one.exponent != 0) return false;
    if (float_to_decimal(0.0).digits != 0) return false;
    const auto negative_zero = float_to_decimal(-0.0);
    if (!negative_zero.negative || negative_zero.digits != 0) return false;
    return true;
}

namespace {

void normalize_exponent(char *text) noexcept {
    char *mark = strchr(text, 'e');
    if (mark == nullptr) return;
    char *digits = mark + 1;
    if (*digits == '+' || *digits == '-') digits += 1;
    while (*digits == '0' && digits[1] != '\0') {
        memmove(digits, digits + 1, strlen(digits + 1) + 1);
    }
}

bool match_float(String_View got, const char *expected) noexcept {
    char normalized[192] = {};
    usize length         = 0;
    while (expected[length] != '\0' && length + 1 < sizeof(normalized)) {
        normalized[length] = expected[length];
        length += 1;
    }
    normalized[length] = '\0';
    normalize_exponent(normalized);
    if (got == create_string_view(normalized, strlen(normalized))) return true;
    fprintf(stderr, "float mismatch\n  got    %.*s\n  expect %s\n", static_cast<int>(got.size), got.data, normalized);
    return false;
}

template <typename T>
bool is_finite_float(T value) noexcept {
    if constexpr (Is_Same<T, f32>) {
        const u32 bits = bit_cast<u32>(value);
        return ((bits >> 23) & 0xFFu) != 0xFFu;
    } else {
        const u64 bits = bit_cast<u64>(value);
        return ((bits >> 52) & 0x7FFull) != 0x7FFull;
    }
}

template <typename T>
bool check_shortest(T value) noexcept {
    char expected[192] = {};
    const std::to_chars_result result = std::to_chars(expected, expected + sizeof(expected) - 1, value);
    if (result.ec != std::errc{}) return false;
    *result.ptr = '\0';
    const auto text = format<96>("%", as_shortest(value));
    return match_float(to_string_view(text), expected);
}

bool check_fixed(f64 value, int precision) noexcept {
    if (value >= F64_TWO_POW_64 || value <= -F64_TWO_POW_64) return true;
    char expected[192] = {};
    const std::to_chars_result result = std::to_chars(
            expected,
            expected + sizeof(expected) - 1,
            value,
            std::chars_format::fixed,
            precision);
    if (result.ec != std::errc{}) return false;
    *result.ptr = '\0';
    Float_Spec spec{};
    spec.notation   = Float_Notation::FIXED;
    spec.precision  = static_cast<u8>(precision);
    spec.keep_zeros = true;
    const auto text = format<96>("%", as_float(value, spec));
    return match_float(to_string_view(text), expected);
}

bool check_scientific(f64 value, int precision) noexcept {
    char expected[192] = {};
    const std::to_chars_result result = std::to_chars(
            expected,
            expected + sizeof(expected) - 1,
            value,
            std::chars_format::scientific,
            precision);
    if (result.ec != std::errc{}) return false;
    *result.ptr = '\0';

    Float_Spec spec{};
    spec.notation   = Float_Notation::SCIENTIFIC;
    spec.precision  = static_cast<u8>(precision);
    spec.keep_zeros = true;
    const auto text = format<96>("%", as_float(value, spec));
    return match_float(to_string_view(text), expected);
}

u64 g_bits = 0x123456789ABCDEF0ull;

u64 next_bits() noexcept {
    g_bits = g_bits * 6364136223846793005ull + 1ull;
    return g_bits;
}

void check_float_formatting() {
    const f64 samples[] = {
            0.0,
            -0.0,
            1.0,
            2.0,
            10.0,
            0.1,
            0.1 + 0.2,
            1.25,
            1.5,
            2.5,
            3.5,
            9.5,
            10.5,
            1.0e6,
            1.0e20,
            1.0e-4,
            1.0e-6,
            1.0e-7,
            3.14159,
            F64_MIN,
            F64_MAX,
            bit_cast<f64>(u64{1}),
            bit_cast<f64>(u64{0x000FFFFFFFFFFFFFull}),
            bit_cast<f64>(u64{0x0010000000000000ull}),
    };
    for (f64 value : samples) {
        if (!is_finite_float(value)) continue;
        CHECK(check_shortest(value));
        CHECK(check_shortest(-value));
        CHECK(check_fixed(value, 0));
        CHECK(check_fixed(value, 1));
        CHECK(check_fixed(value, 6));
        CHECK(check_scientific(value, 0));
        CHECK(check_scientific(value, 1));
        CHECK(check_scientific(value, 6));
    }
    CHECK(check_shortest(0.1f));
    CHECK(check_shortest(1.0f));
    CHECK(check_shortest(2.0f));
    CHECK(check_shortest(-0.0f));
    CHECK(check_fixed(static_cast<f64>(0.1f), 6));
    CHECK(check_scientific(static_cast<f64>(0.1f), 6));

    for (s32 power = -40; power <= 40; power += 1) {
        const f64 value = bit_cast<f64>((static_cast<u64>(power + 1023) << 52));
        if (!is_finite_float(value) || value == 0.0) continue;
        CHECK(check_shortest(value));
        CHECK(check_fixed(value, 0));
        CHECK(check_scientific(value, 6));
    }
    for (s32 power = 50; power <= 1020; power += 37) {
        const f64 value = bit_cast<f64>((static_cast<u64>(power + 1023) << 52));
        if (!is_finite_float(value)) continue;
        CHECK(check_shortest(value));
        CHECK(check_scientific(value, 6));
    }

    for (usize index = 0; index < 256; index += 1) {
        const f64 value = bit_cast<f64>(next_bits());
        if (!is_finite_float(value)) continue;
        CHECK(check_shortest(value));
        CHECK(check_fixed(value, 2));
        CHECK(check_scientific(value, 6));

        const f32 narrow = bit_cast<f32>(static_cast<u32>(next_bits()));
        if (!is_finite_float(narrow)) continue;
        CHECK(check_shortest(narrow));
        CHECK(check_fixed(static_cast<f64>(narrow), 4));
        CHECK(check_scientific(static_cast<f64>(narrow), 4));
    }
}

struct Format_Count {
    usize allocations = 0;
    usize frees       = 0;
};

void *counting_format_proc(
        Allocator_Mode mode,
        usize size,
        usize old_size,
        usize alignment,
        void *old_memory,
        void *data) noexcept {
    auto *counting = static_cast<Format_Count *>(data);
    if (mode == Allocator_Mode::ALLOCATE) counting->allocations += 1;
    if (mode == Allocator_Mode::FREE) counting->frees += 1;
    return aligned_allocator_proc(mode, size, old_size, alignment, old_memory, nullptr);
}

void *failing_format_proc(
        Allocator_Mode mode,
        usize size,
        usize old_size,
        usize alignment,
        void *old_memory,
        [[maybe_unused]] void *data) noexcept {
    if (mode == Allocator_Mode::GET_CAPS) {
        return aligned_allocator_proc(mode, size, old_size, alignment, old_memory, nullptr);
    }
    return nullptr;
}

} // namespace

void test_format() {
    CHECK(format_checks_work());
    CHECK(to_string_view(format("%2 %% %1", "a", "b")) == "b % a");
    CHECK(to_string_view(format("%0", "z")) == "z");
    CHECK(to_string_view(format("%00%", "z")) == "z");
    CHECK(to_string_view(format("%01", "z")) == "z1");
    CHECK(to_string_view(format("%", S32_MIN)) == "-2147483648");
    CHECK(to_string_view(format("%", true)) == "true");
    CHECK(to_string_view(format("%", 1.5)) == "1.5");
    CHECK(to_string_view(format("%", nullptr)) == "null");
    CHECK(format("%", 1).error == Format_Error::NONE);

    constexpr f64 inf      = bit_cast<f64>(u64{0x7FF0000000000000ull});
    constexpr f64 nan      = bit_cast<f64>(u64{0x7FF8000000000000ull});
    constexpr f64 neg_zero = bit_cast<f64>(u64{0x8000000000000000ull});
    CHECK(to_string_view(format<8>("%", inf)) == "inf");
    CHECK(to_string_view(format<8>("%", nan)) == "nan");
    CHECK(to_string_view(format<8>("%", neg_zero)) == "-0");

    const void *pointer = reinterpret_cast<const void *>(static_cast<uptr>(0xAB));
    auto hex_text       = format<32>("%", pointer);
    String_View hex     = to_string_view(hex_text);
    CHECK(begins_with(hex, String_View{"0x"}));
    CHECK(ends_with(hex, String_View{"ab"}));

    Integer_Spec hex_spec{};
    hex_spec.base       = Int_Base::HEX;
    hex_spec.min_digits = 4;
    hex_spec.prefix     = true;
    CHECK(to_string_view(format("%", as_integer(s32{-255}, hex_spec))) == "-0x00ff");
    hex_spec.upper = true;
    CHECK(to_string_view(format("%", as_integer(s32{-255}, hex_spec))) == "-0X00FF");
    CHECK(to_string_view(format("%", as_hex(u32{255}, 4))) == "00ff");
    CHECK(to_string_view(format("%", as_bin(u32{5}))) == "101");

    Integer_Spec show_plus{};
    show_plus.plus = true;
    CHECK(to_string_view(format("%", as_integer(4, show_plus))) == "+4");

    Float_Spec fixed{};
    fixed.notation  = Float_Notation::FIXED;
    fixed.precision = 2;
    CHECK(to_string_view(format("%", as_float(3.14159, fixed))) == "3.14");
    fixed.keep_zeros = true;
    CHECK(to_string_view(format("%", as_float(1.5, fixed))) == "1.50");

    CHECK(to_string_view(format("%", align_right(42, 5))) == "   42");
    CHECK(to_string_view(format("%", align_left(42, 5, '.'))) == "42...");
    CHECK(to_string_view(format("%", align_center(7, 4))) == " 7  ");
    CHECK(to_string_view(format("%", align_right(as_hex(u32{255}, 4), 8))) == "    00ff");

    Basic_Format_Text<char, 4> small;
    CHECK(format_to(&small, "abcdef") == Format_Error::TRUNCATED);
    CHECK(small.error == Format_Error::TRUNCATED);
    CHECK(small.dropped == 3);
    CHECK(small.allocated == nullptr);
    CHECK(to_string_view(small) == "abc");

    Basic_Format_Text<char, 4> replaced;
    CHECK(format_to(&replaced, "%", char32{0x100}) == Format_Error::UNREPRESENTABLE_CHAR);
    CHECK(to_string_view(replaced) == "?");

    constexpr String_View pattern = "v=%";
    CHECK(to_string_view(format<8>(runtime_format(pattern), 7)) == "v=7");

    set_assertion_handler(ignore_assertion);
    auto unused = format<8>(runtime_format("%"), 1, 2);
    CHECK(unused.error == Format_Error::UNUSED_ARGUMENT);
    CHECK(to_string_view(unused) == "1");

    auto missing = format<32>(runtime_format("% %"), "a");
    CHECK(missing.error == Format_Error::MISSING_ARGUMENT);
    CHECK(to_string_view(missing) == "a <missing arg 2>");

    auto bad_index = format<32>(runtime_format("%99999999999999999999%"), "a");
    CHECK(bad_index.error == Format_Error::INDEX_OUT_OF_RANGE);
    CHECK(to_string_view(bad_index) == "<bad index>a");

    auto bad_directive = format<32>(runtime_format("%d"), 1);
    CHECK(bad_directive.error == Format_Error::INVALID_DIRECTIVE);
    CHECK(to_string_view(bad_directive) == "<bad directive>");
    reset_assertion_handler();

    constexpr char accent[] = {'\xC3', '\xA9', 0};
    CHECK(to_string_view(format("%", String_View{accent})) == String_View{accent});

    Static_Array<int, 4> numbers{};
    CHECK(to_string_view(format("%", numbers)) == "[]");
    append(&numbers, 1);
    append(&numbers, 2);
    CHECK(to_string_view(format("%", numbers)) == "[1, 2]");

    const int slice_values[] = {1, 2};
    CHECK(to_string_view(format("%", Slice<const int>{})) == "[]");
    CHECK(to_string_view(format("%", create_slice(slice_values, 2))) == "[1, 2]");

    Static_String<8> fixed_text{};
    append(&fixed_text, "hi");
    CHECK(to_string_view(format("%", fixed_text)) == "hi");

    String owned = create_string("yo");
    CHECK(to_string_view(format("%", owned)) == "yo");
    destroy(&owned);

    Array<int> heap{};
    append(&heap, 7);
    CHECK(to_string_view(format("%", heap)) == "[7]");
    destroy(&heap);

    constexpr sample::Vec2 value{3, 4};
    CHECK(to_string_view(format("%", value)) == "(3, 4)");

    CHECK(to_string_view(format("%", as_shortest(10.0))) == "10");
    CHECK(to_string_view(format("%", as_shortest(0.1))) == "0.1");
    CHECK(to_string_view(format("%", as_shortest(-0.0))) == "-0");
    CHECK(float_to_decimal(bit_cast<f64>(u64{0x7FF8000000000000ull})).nan);
    CHECK(!float_to_decimal(bit_cast<f64>(u64{0xFFF8000000000000ull})).negative);
    CHECK(float_to_decimal(bit_cast<f64>(u64{0xFFF0000000000000ull})).infinite);
    CHECK(float_to_decimal(bit_cast<f64>(u64{0xFFF0000000000000ull})).negative);
    CHECK(to_string_view(format("%", as_fixed(3.14159, 2))) == "3.14");
    CHECK(to_string_view(format("%", as_fixed(1.5, 0))) == "2");
    CHECK(to_string_view(format("%", as_fixed(2.5, 0))) == "2");
    CHECK(to_string_view(format("%", as_fixed(1.6, 0))) == "2");
    CHECK(to_string_view(format("%", as_scientific(1.5, 1))) == "1.5e+0");
    CHECK(format("%", char32{0xE9}).error == Format_Error::UNREPRESENTABLE_CHAR);
    CHECK(to_string_view(format("%", char32{0xE9})) == "?");
    CHECK(to_string_view(format("%", align_left("abc", 5))) == "abc  ");
    CHECK(contains(to_string_view(format<32>("%", as_fixed(1.0e20, 2))), 'e'));

    auto finished = format("%", 7);
    CHECK(finished.data[finished.size] == '\0');
    CHECK(finished.allocated == nullptr);
    destroy(&finished);
    CHECK(finished.size == 0);
    CHECK(finished.allocated == nullptr);

    if (has_temporary_storage()) destroy_temporary_storage();

    constexpr usize extra  = 40;
    constexpr usize length = FORMAT_TEXT_CAPACITY + extra;
    char long_text[length + 1];
    for (usize index = 0; index < length; index += 1) {
        long_text[index] = 'a';
    }
    long_text[length] = '\0';

    char exact[FORMAT_TEXT_CAPACITY];
    for (usize index = 0; index < FORMAT_TEXT_CAPACITY - 1; index += 1) {
        exact[index] = 'b';
    }
    exact[FORMAT_TEXT_CAPACITY - 1] = '\0';

    {
        Allocator failing{};
        failing.proc = failing_format_proc;
        NOSTD_PUSH_ALLOCATOR(failing);
        auto failed = format("%", long_text);
        CHECK(failed.error == Format_Error::ALLOCATION_FAILED);
        CHECK(failed.allocated == nullptr);
        CHECK(failed.size == FORMAT_TEXT_CAPACITY - 1);
        CHECK(failed.dropped == length - failed.size);
        CHECK(to_string_view(failed)[0] == 'a');
        CHECK(!has_temporary_storage());

        auto temporary = tformat("%", "temp");
        CHECK(temporary.error == Format_Error::NONE);
        CHECK(temporary.data != nullptr);
        CHECK(temporary.data[temporary.size] == '\0');
        CHECK(to_string_view(temporary) == "temp");
        CHECK(has_temporary_storage());
    }
    destroy_temporary_storage();

    Format_Count count{};
    Allocator counting{};
    counting.proc = counting_format_proc;
    counting.data = &count;
    {
        NOSTD_PUSH_ALLOCATOR(counting);
        auto fits = format("%", 4);
        CHECK(fits.allocated == nullptr);
        CHECK(count.allocations == 0);
        CHECK(!has_temporary_storage());

        auto full = format("%", exact);
        CHECK(full.error == Format_Error::NONE);
        CHECK(full.allocated == nullptr);
        CHECK(full.size == FORMAT_TEXT_CAPACITY - 1);
        CHECK(to_string_view(full) == String_View{exact});
        CHECK(count.allocations == 0);

        auto spilled = format("%", long_text);
        CHECK(spilled.error == Format_Error::NONE);
        CHECK(spilled.dropped == 0);
        CHECK(spilled.allocated != nullptr);
        CHECK(spilled.allocated[spilled.size] == '\0');
        CHECK(to_string_view(spilled) == String_View{long_text});
        CHECK(!has_temporary_storage());
        CHECK(count.allocations == 1);
        const uptr spilled_address = reinterpret_cast<uptr>(spilled.allocated);
        const uptr spilled_object  = reinterpret_cast<uptr>(&spilled);
        CHECK(spilled_address < spilled_object || spilled_address >= spilled_object + sizeof(spilled));
        destroy(&spilled);
        CHECK(spilled.allocated == nullptr);
        CHECK(spilled.size == 0);
        CHECK(count.frees == 1);

        auto spilled_runtime = format(runtime_format("%"), long_text);
        CHECK(spilled_runtime.error == Format_Error::NONE);
        CHECK(to_string_view(spilled_runtime) == String_View{long_text});
        CHECK(count.allocations == 2);
        destroy(&spilled_runtime);
        CHECK(count.frees == 2);

        auto temporary = tformat("%", "one");
        auto another   = tformat("%", long_text);
        CHECK(temporary.error == Format_Error::NONE);
        CHECK(another.error == Format_Error::NONE);
        CHECK(temporary.dropped == 0);
        CHECK(another.dropped == 0);
        CHECK(temporary.data[temporary.size] == '\0');
        CHECK(another.data[another.size] == '\0');
        CHECK(to_string_view(temporary) == "one");
        CHECK(to_string_view(another) == String_View{long_text});
        CHECK(count.allocations == 2);
        CHECK(has_temporary_storage());
        CHECK(get_used_bytes(*get_temporary_storage()) >= FORMAT_TEMPORARY_CAPACITY);
        const uptr temporary_address = reinterpret_cast<uptr>(temporary.data);
        const uptr temporary_object  = reinterpret_cast<uptr>(&temporary);
        CHECK(temporary_address < temporary_object || temporary_address >= temporary_object + sizeof(temporary));

        auto runtime_temporary = tformat(runtime_format("%"), "rt");
        CHECK(runtime_temporary.error == Format_Error::NONE);
        CHECK(to_string_view(runtime_temporary) == "rt");
        CHECK(to_string_view(temporary) == "one");
        CHECK(count.allocations == 2);
        CHECK(count.frees == 2);
    }
    destroy_temporary_storage();

    Arena_Options tiny{};
    tiny.initial_capacity = FORMAT_TEMPORARY_CAPACITY / 2;
    tiny.max_capacity     = FORMAT_TEMPORARY_CAPACITY / 2;
    tiny.growth           = Arena_Growth::FIXED;
    init_temporary_storage(tiny);
    auto temp_failed = tformat("%", long_text);
    CHECK(temp_failed.error == Format_Error::ALLOCATION_FAILED);
    CHECK(temp_failed.data == nullptr);
    CHECK(temp_failed.size == 0);
    CHECK(temp_failed.dropped == length);
    destroy_temporary_storage();

    CHECK(!has_temporary_storage());
    String from_allocator = format(get_allocator(), "%", long_text);
    CHECK(!has_temporary_storage());
    CHECK(from_allocator == long_text);
    CHECK(from_allocator.data[from_allocator.size] == '\0');
    destroy(&from_allocator);

    check_float_formatting();
}
