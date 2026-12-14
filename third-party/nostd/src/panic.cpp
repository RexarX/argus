#include <nostd/panic.hpp>

#include <nostd/atomic.hpp>
#include <nostd/format.hpp>
#include <nostd/io.hpp>
#include <nostd/platform.hpp>
#include <nostd/source_code_location.hpp>
#include <nostd/string_view.hpp>
#include <nostd/types.hpp>

#include <stdlib.h>

namespace nostd {

namespace {

void write_location(const Source_Code_Location &location) noexcept {
    String_View file_name     = location.file != nullptr ? String_View{location.file} : String_View{"?"};
    String_View function_name = location.function != nullptr ? String_View{location.function} : String_View{"?"};

    char storage[SOURCE_LOCATION_TEXT_CAPACITY] = {};
    Format_Buffer buffer;
    init(&buffer, storage, SOURCE_LOCATION_TEXT_CAPACITY);
    format_to(&buffer, "\n  at %:%:% in %\n", file_name, location.line, location.column, function_name);
    write_stderr(to_string_view(buffer));
}

bool default_panic_handler(
        const char *message,
        usize message_size,
        const Source_Code_Location &location) noexcept {
    write_stderr("panic: ");
    write_stderr(create_string_view(message, message_size));
    write_location(location);
    return true;
}

// The handler is shared. The reentrancy flag is per thread: a shared flag would
// abort a second thread that panics while the first is still inside its handler.
Panic_Handler g_panic_handler           = default_panic_handler;
thread_local bool g_panicking  = false;

[[nodiscard]] Panic_Handler load_panic_handler() noexcept {
    return atomic_load(&g_panic_handler, Memory_Order::ACQUIRE);
}

void store_panic_handler(Panic_Handler handler) noexcept {
    atomic_store(&g_panic_handler, handler, Memory_Order::RELEASE);
}

} // namespace

void detail::panic_with_message(
        const char *message,
        usize message_size,
        const Source_Code_Location &location) noexcept {
    if (g_panicking) [[unlikely]] {
        NOSTD_DEBUG_BREAK();
        abort();
    }

    g_panicking           = true;
    Panic_Handler handler = load_panic_handler();
    bool should_abort     = true;
    if (handler != nullptr) [[likely]] {
        should_abort = handler(message, message_size, location);
    }
    g_panicking = false;
    if (!should_abort) return;

    NOSTD_DEBUG_BREAK();
    abort();
}

void set_panic_handler(Panic_Handler handler) noexcept {
    store_panic_handler(handler != nullptr ? handler : default_panic_handler);
}

Panic_Handler get_panic_handler() noexcept { return load_panic_handler(); }

void reset_panic_handler() noexcept {
    store_panic_handler(default_panic_handler);
}

} // namespace nostd
