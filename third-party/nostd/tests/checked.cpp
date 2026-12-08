#include <nostd/checked.hpp>

#include <nostd/assert.hpp>
#include <nostd/compiler.hpp>
#include <nostd/panic.hpp>
#include <nostd/string_view.hpp>
#include <nostd/types.hpp>

#include "check.hpp"

using namespace nostd;

namespace {

constexpr bool try_add_s8() noexcept {
    s8 value = 9;
    if (!try_add(&value, s8{20}, s8{22}) || value != 42) return false;
    if (!try_add(&value, S8_MAX, s8{0}) || value != S8_MAX) return false;
    if (!try_add(&value, S8_MIN, s8{1}) || value != S8_MIN + 1) return false;
    value = 9;
    if (try_add(&value, S8_MAX, s8{1}) || value != 9) return false;
    value = 9;
    if (try_add(&value, S8_MIN, s8{-1}) || value != 9) return false;
    return true;
}

constexpr bool try_add_u8() noexcept {
    u8 value = 9;
    if (!try_add(&value, u8{200}, u8{50}) || value != 250) return false;
    if (!try_add(&value, u8{0}, u8{0}) || value != 0) return false;
    value = 9;
    if (try_add(&value, u8{200}, u8{56}) || value != 9) return false;
    value = 9;
    if (try_add(&value, U8_MAX, u8{1}) || value != 9) return false;
    return true;
}

constexpr bool try_add_s64() noexcept {
    s64 value = 9;
    if (!try_add(&value, s64{-5}, s64{-3}) || value != -8) return false;
    if (!try_add(&value, S64_MAX, s64{0}) || value != S64_MAX) return false;
    value = 9;
    if (try_add(&value, S64_MAX, s64{1}) || value != 9) return false;
    value = 9;
    if (try_add(&value, S64_MIN, s64{-1}) || value != 9) return false;
    return true;
}

constexpr bool try_add_u64() noexcept {
    u64 value = 9;
    if (!try_add(&value, u64{20}, u64{22}) || value != 42) return false;
    if (!try_add(&value, U64_MAX, u64{0}) || value != U64_MAX) return false;
    value = 9;
    if (try_add(&value, U64_MAX, u64{1}) || value != 9) return false;
    return true;
}

constexpr bool try_add_long() noexcept {
    long value           = 9;
    const long max_value = sizeof(long) == sizeof(s32) ? static_cast<long>(S32_MAX) : static_cast<long>(S64_MAX);
    const long min_value = sizeof(long) == sizeof(s32) ? static_cast<long>(S32_MIN) : static_cast<long>(S64_MIN);
    if (!try_add(&value, long{20}, long{22}) || value != 42) return false;
    value = 9;
    if (try_add(&value, max_value, long{1}) || value != 9) return false;
    value = 9;
    if (try_add(&value, min_value, long{-1}) || value != 9) return false;
    return true;
}

constexpr bool try_subtract_s8() noexcept {
    s8 value = 9;
    if (!try_subtract(&value, s8{5}, s8{3}) || value != 2) return false;
    if (!try_subtract(&value, S8_MIN, s8{0}) || value != S8_MIN) return false;
    value = 9;
    if (try_subtract(&value, S8_MIN, s8{1}) || value != 9) return false;
    value = 9;
    if (try_subtract(&value, S8_MAX, s8{-1}) || value != 9) return false;
    return true;
}

constexpr bool try_subtract_u8() noexcept {
    u8 value = 9;
    if (!try_subtract(&value, u8{5}, u8{3}) || value != 2) return false;
    if (!try_subtract(&value, u8{0}, u8{0}) || value != 0) return false;
    value = 9;
    if (try_subtract(&value, u8{0}, u8{1}) || value != 9) return false;
    return true;
}

constexpr bool try_subtract_s64() noexcept {
    s64 value = 9;
    if (!try_subtract(&value, s64{5}, s64{3}) || value != 2) return false;
    value = 9;
    if (try_subtract(&value, S64_MIN, s64{1}) || value != 9) return false;
    value = 9;
    if (try_subtract(&value, S64_MAX, s64{-1}) || value != 9) return false;
    return true;
}

constexpr bool try_subtract_u64() noexcept {
    u64 value = 9;
    if (!try_subtract(&value, u64{5}, u64{3}) || value != 2) return false;
    value = 9;
    if (try_subtract(&value, u64{0}, u64{1}) || value != 9) return false;
    return true;
}

constexpr bool try_multiply_s8() noexcept {
    s8 value = 9;
    if (!try_multiply(&value, s8{11}, s8{11}) || value != 121) return false;
    if (!try_multiply(&value, S8_MIN, s8{0}) || value != 0) return false;
    if (!try_multiply(&value, S8_MIN, s8{1}) || value != S8_MIN) return false;
    if (!try_multiply(&value, s8{2}, s8{-64}) || value != S8_MIN) return false;
    if (!try_multiply(&value, s8{-2}, s8{-63}) || value != 126) return false;
    value = 9;
    if (try_multiply(&value, S8_MAX, s8{2}) || value != 9) return false;
    value = 9;
    if (try_multiply(&value, S8_MIN, s8{-1}) || value != 9) return false;
    value = 9;
    if (try_multiply(&value, s8{-2}, s8{-64}) || value != 9) return false;
    return true;
}

constexpr bool try_multiply_u8() noexcept {
    u8 value = 9;
    if (!try_multiply(&value, u8{15}, u8{17}) || value != 255) return false;
    if (!try_multiply(&value, u8{0}, U8_MAX) || value != 0) return false;
    value = 9;
    if (try_multiply(&value, u8{16}, u8{16}) || value != 9) return false;
    return true;
}

constexpr bool try_multiply_s64() noexcept {
    s64 value = 9;
    if (!try_multiply(&value, s64{3}, s64{4}) || value != 12) return false;
    if (!try_multiply(&value, S64_MAX, s64{1}) || value != S64_MAX) return false;
    if (!try_multiply(&value, S64_MIN, s64{1}) || value != S64_MIN) return false;
    value = 9;
    if (try_multiply(&value, S64_MIN, s64{-1}) || value != 9) return false;
    value = 9;
    if (try_multiply(&value, S64_MAX, s64{2}) || value != 9) return false;
    return true;
}

constexpr bool try_multiply_u64() noexcept {
    u64 value = 9;
    if (!try_multiply(&value, u64{4}, u64{8}) || value != 32) return false;
    if (!try_multiply(&value, u64{0}, U64_MAX) || value != 0) return false;
    if (!try_multiply(&value, U64_MAX, u64{1}) || value != U64_MAX) return false;
    value = 9;
    if (try_multiply(&value, U64_MAX, u64{2}) || value != 9) return false;
    return true;
}

constexpr bool try_multiply_unsigned_long() noexcept {
    unsigned long value           = 9;
    const unsigned long max_value = ~static_cast<unsigned long>(0);
    if (!try_multiply(&value, static_cast<unsigned long>(4), static_cast<unsigned long>(8)) || value != 32) {
        return false;
    }
    value = 9;
    if (try_multiply(&value, max_value, static_cast<unsigned long>(2)) || value != 9) return false;
    return true;
}

constexpr bool try_divide_s8() noexcept {
    s8 value = 9;
    if (!try_divide(&value, s8{10}, s8{3}) || value != 3) return false;
    if (!try_divide(&value, s8{-7}, s8{2}) || value != -3) return false;
    if (!try_divide(&value, S8_MIN, s8{1}) || value != S8_MIN) return false;
    value = 9;
    if (try_divide(&value, s8{1}, s8{0}) || value != 9) return false;
    value = 9;
    if (try_divide(&value, S8_MIN, s8{-1}) || value != 9) return false;
    return true;
}

constexpr bool try_divide_u8() noexcept {
    u8 value = 9;
    if (!try_divide(&value, u8{10}, u8{3}) || value != 3) return false;
    value = 9;
    if (try_divide(&value, u8{1}, u8{0}) || value != 9) return false;
    return true;
}

constexpr bool try_divide_s64() noexcept {
    s64 value = 9;
    if (!try_divide(&value, s64{20}, s64{4}) || value != 5) return false;
    value = 9;
    if (try_divide(&value, s64{1}, s64{0}) || value != 9) return false;
    value = 9;
    if (try_divide(&value, S64_MIN, s64{-1}) || value != 9) return false;
    return true;
}

constexpr bool try_divide_u64() noexcept {
    u64 value = 9;
    if (!try_divide(&value, u64{20}, u64{4}) || value != 5) return false;
    value = 9;
    if (try_divide(&value, u64{1}, u64{0}) || value != 9) return false;
    return true;
}

constexpr bool try_modulo_s8() noexcept {
    s8 value = 9;
    if (!try_modulo(&value, s8{10}, s8{3}) || value != 1) return false;
    if (!try_modulo(&value, s8{-7}, s8{2}) || value != -1) return false;
    value = 9;
    if (try_modulo(&value, s8{1}, s8{0}) || value != 9) return false;
    value = 9;
    if (try_modulo(&value, S8_MIN, s8{-1}) || value != 9) return false;
    return true;
}

constexpr bool try_modulo_u8() noexcept {
    u8 value = 9;
    if (!try_modulo(&value, u8{10}, u8{3}) || value != 1) return false;
    value = 9;
    if (try_modulo(&value, u8{1}, u8{0}) || value != 9) return false;
    return true;
}

constexpr bool try_modulo_s64() noexcept {
    s64 value = 9;
    if (!try_modulo(&value, s64{20}, s64{6}) || value != 2) return false;
    value = 9;
    if (try_modulo(&value, S64_MIN, s64{-1}) || value != 9) return false;
    return true;
}

constexpr bool try_modulo_u64() noexcept {
    u64 value = 9;
    if (!try_modulo(&value, u64{20}, u64{6}) || value != 2) return false;
    value = 9;
    if (try_modulo(&value, u64{1}, u64{0}) || value != 9) return false;
    return true;
}

constexpr bool try_negate_s8() noexcept {
    s8 value = 9;
    if (!try_negate(&value, s8{-5}) || value != 5) return false;
    if (!try_negate(&value, s8{0}) || value != 0) return false;
    if (!try_negate(&value, S8_MAX) || value != -S8_MAX) return false;
    value = 9;
    if (try_negate(&value, S8_MIN) || value != 9) return false;
    return true;
}

constexpr bool try_negate_u8() noexcept {
    u8 value = 9;
    if (!try_negate(&value, u8{0}) || value != 0) return false;
    value = 9;
    if (try_negate(&value, u8{1}) || value != 9) return false;
    return true;
}

constexpr bool try_negate_s64() noexcept {
    s64 value = 9;
    if (!try_negate(&value, s64{-5}) || value != 5) return false;
    if (!try_negate(&value, S64_MAX) || value != -S64_MAX) return false;
    value = 9;
    if (try_negate(&value, S64_MIN) || value != 9) return false;
    return true;
}

constexpr bool try_negate_u64() noexcept {
    u64 value = 9;
    if (!try_negate(&value, u64{0}) || value != 0) return false;
    value = 9;
    if (try_negate(&value, u64{1}) || value != 9) return false;
    return true;
}

constexpr bool checked_math_works() noexcept {
    if (!try_add_s8()) return false;
    if (!try_add_u8()) return false;
    if (!try_add_s64()) return false;
    if (!try_add_u64()) return false;
    if (!try_add_long()) return false;
    if (!try_subtract_s8()) return false;
    if (!try_subtract_u8()) return false;
    if (!try_subtract_s64()) return false;
    if (!try_subtract_u64()) return false;
    if (!try_multiply_s8()) return false;
    if (!try_multiply_u8()) return false;
    if (!try_multiply_s64()) return false;
    if (!try_multiply_u64()) return false;
    if (!try_multiply_unsigned_long()) return false;
    if (!try_divide_s8()) return false;
    if (!try_divide_u8()) return false;
    if (!try_divide_s64()) return false;
    if (!try_divide_u64()) return false;
    if (!try_modulo_s8()) return false;
    if (!try_modulo_u8()) return false;
    if (!try_modulo_s64()) return false;
    if (!try_modulo_u64()) return false;
    if (!try_negate_s8()) return false;
    if (!try_negate_u8()) return false;
    if (!try_negate_s64()) return false;
    if (!try_negate_u64()) return false;

    if (checked_add(s8{20}, s8{22}) != 42) return false;
    if (checked_add(u64{20}, u64{22}) != 42) return false;
    if (checked_add(long{2}, long{3}) != 5) return false;
    if (checked_subtract(s64{5}, s64{3}) != 2) return false;
    if (checked_multiply(u8{12}, u8{10}) != 120) return false;
    if (checked_divide(s8{-7}, s8{2}) != -3) return false;
    if (checked_modulo(s8{-7}, s8{2}) != -1) return false;
    if (checked_negate(s32{-5}) != 5) return false;

    if (add(s8{20}, s8{22}) != 42) return false;
    if (add(u64{20}, u64{22}) != 42) return false;
    if (add(long{2}, long{3}) != 5) return false;
    if (subtract(s64{5}, s64{3}) != 2) return false;
    if (multiply(u8{12}, u8{10}) != 120) return false;
    if (divide(s8{-7}, s8{2}) != -3) return false;
    if (modulo(s8{-7}, s8{2}) != -1) return false;
    if (negate(s32{-5}) != 5) return false;
    if (negate(u64{0}) != 0) return false;
    return true;
}

#if !NOSTD_DEBUG_MODE
constexpr bool plain_math_wraps() noexcept {
    if (add(U8_MAX, u8{1}) != 0) return false;
    if (add(S8_MAX, s8{1}) != S8_MIN) return false;
    if (add(S64_MAX, s64{1}) != S64_MIN) return false;
    if (subtract(u8{0}, u8{1}) != U8_MAX) return false;
    if (subtract(S8_MIN, s8{1}) != S8_MAX) return false;
    if (subtract(S64_MIN, s64{1}) != S64_MAX) return false;
    if (multiply(u8{16}, u8{16}) != 0) return false;
    if (multiply(s8{16}, s8{16}) != 0) return false;
    if (multiply(S64_MAX, s64{2}) != s64{-2}) return false;
    if (negate(u8{1}) != U8_MAX) return false;
    if (negate(S8_MIN) != S8_MIN) return false;
    if (negate(S64_MIN) != S64_MIN) return false;
    // Narrower than int, so the quotient is computed in int and then wrapped.
    if (divide(S8_MIN, s8{-1}) != S8_MIN) return false;
    if (modulo(S8_MIN, s8{-1}) != 0) return false;
    return true;
}
#endif

String_View g_message;
char g_message_buffer[64] = {};
usize g_message_size      = 0;
String_View g_assert_message;
char g_assert_buffer[64] = {};
usize g_assert_size       = 0;
bool g_called             = false;

bool on_assert(
        const char *,
        usize,
        const char *message,
        usize message_size,
        const Source_Code_Location &) noexcept {
    g_assert_size = message_size < 63 ? message_size : 63;
    for (usize index = 0; index < g_assert_size; index += 1) {
        g_assert_buffer[index] = message[index];
    }
    g_assert_message = create_string_view(g_assert_buffer, g_assert_size);
    return false;
}

bool on_panic(const char *message, usize message_size, const Source_Code_Location &) noexcept {
    g_called       = true;
    g_message_size = message_size < 63 ? message_size : 63;
    for (usize index = 0; index < g_message_size; index += 1) {
        g_message_buffer[index] = message[index];
    }
    g_message = create_string_view(g_message_buffer, g_message_size);
    return false;
}

// Out of line so the noreturn call does not make the checks below unreachable.
NOSTD_NO_INLINE void panic_on_add() noexcept {
    (void)checked_add(S8_MAX, s8{1});
}

#if NOSTD_DEBUG_MODE
NOSTD_NO_INLINE void panic_on_plain_add() noexcept {
    (void)add(S8_MAX, s8{1});
}

NOSTD_NO_INLINE void panic_on_plain_subtract() noexcept {
    (void)subtract(S8_MIN, s8{1});
}

NOSTD_NO_INLINE void panic_on_plain_multiply() noexcept {
    (void)multiply(s8{16}, s8{16});
}

NOSTD_NO_INLINE void panic_on_plain_divide() noexcept {
    (void)divide(S8_MIN, s8{-1});
}

NOSTD_NO_INLINE void panic_on_plain_modulo() noexcept {
    (void)modulo(S8_MIN, s8{-1});
}

NOSTD_NO_INLINE void panic_on_plain_negate() noexcept {
    (void)negate(S8_MIN);
}
#endif

} // namespace

void test_checked() {
    CHECK(checked_math_works());

    Assertion_Handler previous_assert = get_assertion_handler();
    set_assertion_handler(on_assert);
    Panic_Handler original = get_panic_handler();
    set_panic_handler(on_panic);
    g_called = false;
    panic_on_add();
    CHECK(g_called);
#if NOSTD_ASSERTIONS_ENABLED
    CHECK(g_assert_message == "Integer add overflow: 127 + 1!");
#endif
    CHECK(g_message == "Integer add overflow!");
#if NOSTD_DEBUG_MODE
    g_called = false;
    panic_on_plain_add();
    CHECK(g_called);
#if NOSTD_ASSERTIONS_ENABLED
    CHECK(g_assert_message == "Integer add overflow: 127 + 1!");
#endif
    CHECK(g_message == "Integer add overflow!");

    g_called = false;
    panic_on_plain_subtract();
    CHECK(g_called);
    CHECK(g_message == "Integer subtract overflow!");

    g_called = false;
    panic_on_plain_multiply();
    CHECK(g_called);
    CHECK(g_message == "Integer multiply overflow!");

    g_called = false;
    panic_on_plain_divide();
    CHECK(g_called);
    CHECK(g_message == "Integer divide overflow!");

    g_called = false;
    panic_on_plain_modulo();
    CHECK(g_called);
    CHECK(g_message == "Integer remainder overflow!");

    g_called = false;
    panic_on_plain_negate();
    CHECK(g_called);
    CHECK(g_message == "Integer negate overflow!");
#else
    CHECK(plain_math_wraps());
#endif
    set_panic_handler(original);
    set_assertion_handler(previous_assert);
}
