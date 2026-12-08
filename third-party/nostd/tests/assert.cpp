#include <nostd/assert.hpp>

#include <nostd/format.hpp>
#include <nostd/source_code_location.hpp>
#include <nostd/string_view.hpp>
#include <nostd/types.hpp>

#include "check.hpp"

using namespace nostd;

namespace {

String_View g_expression;
char g_message[64]   = {};
usize g_message_size = 0;
Source_Code_Location g_location;
bool g_called        = false;
bool g_has_message   = false;
usize g_full_message_size = 0;
bool g_terminated = false;

struct Diagnostic_Value {};

void format_one(Format_Buffer *buffer, const Diagnostic_Value &) noexcept {
    append_ascii(buffer, "custom");
}

bool on_assert(
        const char *expression,
        usize expression_size,
        const char *message,
        usize message_size,
        const Source_Code_Location &location) noexcept {
    g_called       = true;
    g_expression   = create_string_view(expression, expression_size);
    g_has_message  = message != nullptr;
    g_full_message_size = message_size;
    g_terminated = message != nullptr && message[message_size] == '\0';
    g_message_size = message_size < 63 ? message_size : 63;
    for (usize index = 0; index < g_message_size; index += 1) {
        g_message[index] = message[index];
    }
    g_location = location;
    return false;
}

bool location_matches(
        const Source_Code_Location &location,
        const char *file,
        u32 file_size,
        u32 line,
        u32 column) noexcept {
    if (location.file != create_string_view(file, file_size)) return false;
    if (location.line != line) return false;
    // GCC has no __builtin_COLUMN(), so the recorded column stays 0.
    // Clang's builtin, used from a macro, reports the closing parenthesis.
#ifdef __clang__
    (void)column;
    if (location.column == 0) return false;
#elif defined(_MSC_VER)
    if (location.column != column) return false;
#elif defined(__GNUC__)
    (void)column;
    if (location.column != 0) return false;
#else
#error "nostd tests: unsupported compiler"
#endif
    return true;
}

} // namespace

void test_assert() {
    Assertion_Handler previous = get_assertion_handler();
    set_assertion_handler(on_assert);

    g_called = false;
    NOSTD_ASSERT(true);
    CHECK(!g_called);

    g_called = false;
    NOSTD_ASSERT(1 == 2, "bad %!", 3);
#if NOSTD_ASSERTIONS_ENABLED
    CHECK(g_called);
    CHECK(g_expression == "1 == 2");
    CHECK(g_has_message);
    CHECK(create_string_view(g_message, g_message_size) == "bad 3!");
    CHECK(location_matches(g_location, __FILE__, sizeof(__FILE__) - 1, __LINE__ - 6, 5));
#else
    CHECK(!g_called);
#endif

    g_called = false;
    NOSTD_VERIFY(false);
    CHECK(g_called);
    CHECK(g_expression == "false");
    CHECK(!g_has_message);
    CHECK(g_message_size == 0);

    g_called = false;
    NOSTD_VERIFY(false, runtime_format("bad %!"), 7);
    CHECK(g_called);
    CHECK(g_has_message);
    CHECK(create_string_view(g_message, g_message_size) == "bad 7!");

    NOSTD_VERIFY(false, "%% %", Diagnostic_Value{});
    CHECK(create_string_view(g_message, g_message_size) == "% custom");
    NOSTD_VERIFY(false, "");
    CHECK(g_has_message);
    CHECK(g_full_message_size == 0);
    CHECK(g_terminated);

    const char bounded[] = {'a', '\0', 'b'};
    NOSTD_VERIFY(false, "%", bounded);
    CHECK(g_full_message_size == 3);
    CHECK(g_message[0] == 'a' && g_message[1] == '\0' && g_message[2] == 'b');
    CHECK(g_terminated);

    char long_message[ASSERTION_MESSAGE_CAPACITY + 1]{};
    for (usize index = 0; index < ASSERTION_MESSAGE_CAPACITY; index += 1) {
        long_message[index] = 'a';
    }
    NOSTD_VERIFY(false, "%", long_message);
    CHECK(g_full_message_size == ASSERTION_MESSAGE_CAPACITY - 1);
    CHECK(g_terminated);

    int condition_calls = 0;
    int argument_calls  = 0;
    NOSTD_ASSERT(++condition_calls == 0, "%", ++argument_calls);
    CHECK(condition_calls == NOSTD_ASSERTIONS_ENABLED);
    CHECK(argument_calls == NOSTD_ASSERTIONS_ENABLED);

    set_assertion_handler(previous);
}
