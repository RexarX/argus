#include <nostd/bit.hpp>
#include <nostd/format.hpp>
#include <nostd/parse.hpp>
#include <nostd/random.hpp>
#include <nostd/string.hpp>

#include <charconv>

#include "check.hpp"

using namespace nostd;

namespace {

template <typename T>
void check_integer(const char *text, u32 base, T expected) {
    const Parse_Result<T, char> parsed = parse_integer<T>(String_View{text}, base);
    CHECK(parsed.error == Parse_Error::NONE);
    CHECK(parsed.value == expected);
    CHECK(is_empty(parsed.remainder));

    if (text[0] == '+') return;
    T oracle = {};
    const std::from_chars_result chars = std::from_chars(text, text + cstring_length(text), oracle, static_cast<int>(base));
    CHECK(chars.ec == std::errc{});
    CHECK(oracle == expected);
}

template <typename T>
void check_float(const char *text, T expected) {
    const Parse_Result<T, char> parsed = parse_float<T>(String_View{text});
    CHECK(parsed.error == Parse_Error::NONE);
    if constexpr (sizeof(T) == 8) {
        CHECK(bit_cast<u64>(parsed.value) == bit_cast<u64>(expected));
    } else {
        CHECK(bit_cast<u32>(parsed.value) == bit_cast<u32>(expected));
    }
    CHECK(is_empty(parsed.remainder));
}

void check_round_trip(f64 value) {
    auto text = format<128>("%", as_shortest(value));
    const Parse_Result<f64, char> parsed = parse_float<f64>(to_string_view(text));
    CHECK(parsed.error == Parse_Error::NONE);
    CHECK(is_empty(parsed.remainder));
    CHECK(bit_cast<u64>(parsed.value) == bit_cast<u64>(value));
    destroy(&text);
}

void check_round_trip32(f32 value) {
    auto text = format<64>("%", as_shortest(value));
    const Parse_Result<f32, char> parsed = parse_float<f32>(to_string_view(text));
    CHECK(parsed.error == Parse_Error::NONE);
    CHECK(bit_cast<u32>(parsed.value) == bit_cast<u32>(value));
    destroy(&text);
}

} // namespace

static_assert(parse_integer<s32>(String_View{"42"}).value == 42);
static_assert(parse_integer<s32>(String_View{"-42"}).value == -42);
static_assert(parse_integer<s32>(String_View{"2A"}, 16).value == 42);
static_assert(parse_integer<s8>(String_View{"-128"}).value == S8_MIN);
static_assert(parse_float<f64>(String_View{"1.5"}).value == 1.5);
static_assert(parse_float<f64>(String_View{"0.5"}).value == 0.5);
static_assert(parse_float<f32>(String_View{"0.5"}).value == 0.5f);
static_assert(parse_bool(String_View{"true"}).value);

void test_parse() {
    check_integer<s32>("0", 10, 0);
    check_integer<s32>("2147483647", 10, S32_MAX);
    check_integer<s64>("-9223372036854775808", 10, S64_MIN);
    check_integer<u32>("ff", 16, 255);
    check_integer<s32>("1010", 2, 10);
    check_integer<s32>("+7", 10, 7);

    const Parse_Result<s32, char> tail = parse_integer<s32>(String_View{"42abc"});
    CHECK(tail.error == Parse_Error::NONE && tail.value == 42 && tail.remainder == "abc");

    const Parse_Result<u32, char> negative = parse_integer<u32>(String_View{"-1"});
    CHECK(negative.error == Parse_Error::INVALID);

    const Parse_Result<s8, char> too_big = parse_integer<s8>(String_View{"128"});
    CHECK(too_big.error == Parse_Error::OUT_OF_RANGE && too_big.value == S8_MAX);

    const Parse_Result<s8, char> too_small = parse_integer<s8>(String_View{"-129"});
    CHECK(too_small.error == Parse_Error::OUT_OF_RANGE && too_small.value == S8_MIN);

    CHECK(parse_integer<s32>(String_View{""}).error == Parse_Error::INVALID);
    CHECK(parse_integer<s32>(String_View{"+"}).error == Parse_Error::INVALID);

    check_float<f64>("0", 0.0);
    check_float<f64>("-0", -0.0);
    check_float<f64>("2", 2.0);
    check_float<f64>("1e2", 100.0);
    check_float<f64>("1.5e-1", 0.15);
    check_float<f32>("1.5", 1.5f);

    const Parse_Result<f64, char> inf = parse_float<f64>(String_View{"+Infinity!"});
    CHECK(inf.error == Parse_Error::NONE && inf.value > F64_MAX && inf.remainder == "!");
    const Parse_Result<f64, char> nan = parse_float<f64>(String_View{"-nan"});
    CHECK(nan.error == Parse_Error::NONE && nan.value != nan.value);

    const Parse_Result<f64, char> overflow = parse_float<f64>(String_View{"1e9999"});
    CHECK(overflow.error == Parse_Error::OUT_OF_RANGE && overflow.value > 0.0);
    const Parse_Result<f64, char> underflow = parse_float<f64>(String_View{"1e-9999"});
    CHECK(underflow.error == Parse_Error::OUT_OF_RANGE && underflow.value == 0.0);

    const Parse_Result<f64, char> stopped = parse_float<f64>(String_View{"1.2.3"});
    CHECK(stopped.error == Parse_Error::NONE && stopped.value == 1.2 && stopped.remainder == ".3");
    CHECK(parse_float<f64>(String_View{"."}).error == Parse_Error::INVALID);
    CHECK(parse_float<f64>(String_View{"1e"}).value == 1.0 && parse_float<f64>(String_View{"1e"}).remainder == "e");

    String_View line = "  true 15 -2.5 rest";
    bool flag = false;
    CHECK(parse_bool(&line, &flag) == Parse_Error::NONE && flag);
    s32 number = 0;
    CHECK(parse_integer(&line, &number) == Parse_Error::NONE && number == 15);
    f64 real = 0;
    CHECK(parse_float(&line, &real) == Parse_Error::NONE && real == -2.5);
    const Parse_Token<char> token = parse_token(&line, String_View{",;"});
    CHECK(token.found && token.value == "rest");

    String_View delimited = "name=value";
    const Parse_Token<char> name = parse_token(&delimited, String_View{"="});
    CHECK(name.found && name.value == "name");
    const Parse_Token<char> equals = parse_token(&delimited, String_View{"="});
    CHECK(equals.found && equals.value == "=");
    const Parse_Token<char> value = parse_token(&delimited, String_View{"="});
    CHECK(value.found && value.value == "value");

    check_round_trip(0.0);
    check_round_trip(-0.0);
    check_round_trip(1.0);
    check_round_trip(-2.5);
    check_round_trip(F64_MAX);
    check_round_trip(F64_MIN);
    check_round_trip(bit_cast<f64>(u64{1}));
    check_round_trip(bit_cast<f64>(u64{0x7FEFFFFFFFFFFFFFull}));
    check_round_trip32(0.1f);
    check_round_trip32(-F32_MAX);
    check_round_trip32(bit_cast<f32>(u32{1}));

    Random_State state = create_random_state(1);
    for (u32 index = 0; index < 64; index += 1) {
        check_round_trip(get_random_f64(&state) * 1e20 - 5e19);
        check_round_trip32(get_random_f32(&state) * 1000.0f);
    }

    char long_digits[820];
    long_digits[0] = '1';
    for (u32 index = 1; index < 810; index += 1) {
        long_digits[index] = '0';
    }
    long_digits[810] = '\0';
    const Parse_Result<f64, char> many = parse_float<f64>(create_string_view(long_digits, 810));
    CHECK(many.error == Parse_Error::OUT_OF_RANGE);

    const char *sample = "123.456";
    f64 from_chars_value = 0;
    const std::from_chars_result chars = std::from_chars(sample, sample + 7, from_chars_value);
    CHECK(chars.ec == std::errc{});
    CHECK(parse_float<f64>(String_View{sample}).value == from_chars_value);
}
