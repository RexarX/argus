#include <argus/log.hpp>

#include <nostd/atomic.hpp>
#include <nostd/io.hpp>
#include <nostd/print.hpp>
#include <nostd/string_view.hpp>

namespace argus::log {

namespace {

Callback g_custom_logger = nullptr;

}

void set_custom_logger(Callback callback) noexcept {
    nostd::atomic_store(&g_custom_logger, callback,
                        nostd::Memory_Order::RELAXED);
}

void reset_custom_logger() noexcept {
    set_custom_logger(nullptr);
}

bool has_custom_logger() noexcept {
    return get_custom_logger() != nullptr;
}

Callback get_custom_logger() noexcept {
    return nostd::atomic_load(&g_custom_logger, nostd::Memory_Order::RELAXED);
}

void log(Level level, nostd::String_View message) noexcept {
    if (const Callback callback = get_custom_logger()) {
        callback(level, message);
        return;
    }
    const auto stream = level >= Level::WARN ? nostd::STDERR : nostd::STDOUT;
    nostd::println(stream, "[%] %", to_string(level), message);
}

}
