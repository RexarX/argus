#include <nostd/panic.hpp>

#include <nostd/compiler.hpp>
#include <nostd/format.hpp>
#include <nostd/source_code_location.hpp>
#include <nostd/string_view.hpp>
#include <nostd/types.hpp>

#include "check.hpp"

using namespace nostd;

namespace {

String_View g_message;
char g_message_buffer[64] = {};
usize g_message_size      = 0;
Source_Code_Location g_location;
bool g_called             = false;
u32 g_expected_line       = 0;
usize g_full_message_size = 0;
bool g_terminated         = false;

struct Diagnostic_Value {};

void format_one(Format_Buffer *buffer, const Diagnostic_Value &) noexcept {
    append_ascii(buffer, "custom");
}

// Out of line so the noreturn call does not make the checks below unreachable.
NOSTD_NO_INLINE void panic_formatted() noexcept {
    g_expected_line = __LINE__ + 1;
    NOSTD_PANIC("boom %!", 42);
}

NOSTD_NO_INLINE void panic_plain() noexcept {
    g_expected_line = __LINE__ + 1;
    NOSTD_PANIC("plain!");
}

bool on_panic(const char *message, usize message_size, const Source_Code_Location &location) noexcept {
    g_called       = true;
    g_full_message_size = message_size;
    g_terminated = message[message_size] == '\0';
    g_message_size = message_size < 63 ? message_size : 63;
    for (usize index = 0; index < g_message_size; index += 1) {
        g_message_buffer[index] = message[index];
    }
    g_message  = create_string_view(g_message_buffer, g_message_size);
    g_location = location;
    return false;
}

bool location_matches(
        const Source_Code_Location &location,
        const char *file,
        usize file_size,
        usize line,
        usize column) noexcept {
    if (location.file != create_string_view(file, file_size)) return false;
    if (location.line != line) return false;
    // GCC has no __builtin_COLUMN(), so the recorded column stays 0.
    // Clang's builtin, used from a macro, reports the closing parenthesis.
#if defined(__clang__)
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

void test_panic() {
    Panic_Handler original = get_panic_handler();
    set_panic_handler(on_panic);
    CHECK(get_panic_handler() == on_panic);

    g_called = false;
    panic_formatted();
    CHECK(g_called);
    CHECK(g_message == "boom 42!");
    CHECK(location_matches(g_location, __FILE__, sizeof(__FILE__) - 1, g_expected_line, 5));

    NOSTD_PANIC(runtime_format("%% %"), Diagnostic_Value{});
    CHECK(g_message == "% custom");
    NOSTD_PANIC("%%");
    CHECK(g_message == "%%");

    char long_message[PANIC_MESSAGE_CAPACITY + 1]{};
    for (usize index = 0; index < PANIC_MESSAGE_CAPACITY; index += 1) {
        long_message[index] = 'a';
    }
    NOSTD_PANIC("%", long_message);
    CHECK(g_full_message_size == PANIC_MESSAGE_CAPACITY - 1);
    CHECK(g_terminated);

    // Test with a plain message and no arguments.
    g_called = false;
    panic_plain();
    CHECK(g_called);
    CHECK(g_message == "plain!");
    CHECK(location_matches(g_location, __FILE__, sizeof(__FILE__) - 1, g_expected_line, 5));

    set_panic_handler(nullptr);
    CHECK(get_panic_handler() != nullptr);
    CHECK(get_panic_handler() != on_panic);
    set_panic_handler(original);
}
