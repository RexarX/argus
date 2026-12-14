#include <nostd/assert.hpp>

#include <nostd/atomic.hpp>
#include <nostd/compiler.hpp>
#include <nostd/format.hpp>
#include <nostd/io.hpp>
#include <nostd/mem/aligned_alloc.hpp>
#include <nostd/mem/arena.hpp>
#include <nostd/mem/temporary_storage.hpp>
#include <nostd/source_code_location.hpp>
#include <nostd/stack_trace.hpp>
#include <nostd/string.hpp>
#include <nostd/string_view.hpp>
#include <nostd/types.hpp>

namespace nostd {

namespace {

bool default_assertion_handler(
        const char *expression,
        usize expression_size,
        const char *message,
        usize message_size,
        const Source_Code_Location &location) noexcept {
    write_stderr("assertion failed: ");
    write_stderr(create_string_view(expression, expression_size));
    write_stderr("\n");
    if (message_size > 0) {
        write_stderr("  ");
        write_stderr(create_string_view(message, message_size));
        write_stderr("\n");
    }

    auto file_name     = location.file != nullptr ? String_View{location.file} : String_View{"?"};
    auto function_name = location.function != nullptr ? String_View{location.function} : String_View{"?"};
    char storage[SOURCE_LOCATION_TEXT_CAPACITY] = {};
    Format_Buffer buffer;
    init(&buffer, storage, SOURCE_LOCATION_TEXT_CAPACITY);
    format_to(&buffer, "  at %:%:% in %\n", file_name, location.line, location.column, function_name);
    write_stderr(to_string_view(buffer));
    return true;
}

void write_assertion_stack_trace(const Stack_Trace &trace) noexcept {
    const bool had_temporary_storage = has_temporary_storage();
    const Arena_Mark mark            = get_temporary_mark();
    // An assertion can fail inside the caller's allocator.
    String text = to_string(trace, HEAP_ALLOCATOR);
    write_stderr("  stack trace:\n");
    write_stderr(text);
    destroy(&text);
    if (had_temporary_storage) {
        rewind_temporary_storage(mark);
    } else {
        destroy_temporary_storage();
    }
}

// The handler is shared. The reentrancy flag is per thread: a shared flag would
// drop one thread's assertion while another thread is inside the handler.
Assertion_Handler g_assertion_handler = default_assertion_handler;
thread_local bool g_handling          = false;

[[nodiscard]] Assertion_Handler load_assertion_handler() noexcept {
    return atomic_load(&g_assertion_handler, Memory_Order::ACQUIRE);
}

void store_assertion_handler(Assertion_Handler handler) noexcept {
    atomic_store(&g_assertion_handler, handler, Memory_Order::RELEASE);
}

} // namespace

NOSTD_NO_INLINE bool handle_assertion(
        const char *expression,
        usize expression_size,
        const char *message,
        usize message_size,
        const Source_Code_Location &location) noexcept {
    if (g_handling) [[unlikely]] {
        return false;
    }

    g_handling                = true;
    Assertion_Handler handler = load_assertion_handler();
    bool should_break         = true;
    if (handler != nullptr) {
        should_break = handler(expression, expression_size, message, message_size, location);
        if (handler == default_assertion_handler) {
            // The assertion macros call this dispatcher after formatting the message.
            write_assertion_stack_trace(capture_stack_trace(1));
        }
    }
    g_handling = false;
    return should_break;
}

void set_assertion_handler(Assertion_Handler handler) noexcept {
    store_assertion_handler(handler != nullptr ? handler : default_assertion_handler);
}

Assertion_Handler get_assertion_handler() noexcept { return load_assertion_handler(); }

void reset_assertion_handler() noexcept {
    store_assertion_handler(default_assertion_handler);
}

} // namespace nostd
