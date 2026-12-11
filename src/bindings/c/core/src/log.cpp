#include <argus/log.h>

#include <argus/allocator.hpp>
#include <argus/detail/nostd_types.hpp>
#include <argus/log.hpp>

#include <nostd/assert.hpp>
#include <nostd/mem/allocator.hpp>
#include <nostd/mem/common.hpp>
#include <nostd/spin_lock.hpp>
#include <nostd/string_view.hpp>
#include <nostd/types.hpp>

#include <cstdarg>
#include <cstdio>

namespace {

struct C_Logger {
    ArgusLogCallback callback = nullptr;
    void* user                = nullptr;
};

nostd::Spin_Lock g_lock;
C_Logger g_logger = {};

void c_thunk(argus::log::Level level, nostd::String_View message) noexcept {
    nostd::lock(&g_lock);
    const C_Logger logger = g_logger;
    nostd::unlock(&g_lock);
    if (logger.callback == nullptr) return;

    char stack[argus::log::INLINE_BUFFER_SIZE] = {};
    auto size                                  = message.size;
    char* text                                 = stack;
    const auto allocator                       = argus::get_default_allocator();
    if (size >= sizeof(stack)) {
        text =
            size != nostd::USIZE_MAX
                ? nostd::allocate_array_uninitialized<char>(allocator, size + 1)
                : nullptr;
        if (text == nullptr) {
            text = stack;
            size = sizeof(stack) - 1;
        }
    }
    nostd::copy_memory(text, message.data, size);
    text[size] = '\0';
    logger.callback(static_cast<ArgusLogLevel>(level), text, logger.user);
    if (text != stack) nostd::free(allocator, text);
}

void v_log(argus::log::Level level, const char* fmt, va_list args) noexcept {
    NOSTD_ASSERT(fmt != nullptr);

    char stack[argus::log::INLINE_BUFFER_SIZE] = {};
    va_list args_copy;
    va_copy(args_copy, args);
    const int written = std::vsnprintf(stack, sizeof(stack), fmt, args_copy);
    va_end(args_copy);
    if (written < 0) {
        argus::log::log(level, fmt);
        return;
    }
    const auto size = static_cast<usize>(written);
    if (size < sizeof(stack)) {
        argus::log::log(level, nostd::create_string_view(stack, size));
        return;
    }

    const auto allocator = argus::get_default_allocator();
    auto* text = nostd::allocate_array_uninitialized<char>(allocator, size + 1);
    if (text == nullptr) {
        argus::log::log(level,
                        nostd::create_string_view(stack, sizeof(stack) - 1));
        return;
    }
    std::vsnprintf(text, size + 1, fmt, args);
    argus::log::log(level, nostd::create_string_view(text, size));
    nostd::free(allocator, text);
}

}

extern "C" {

void argus_log_set_custom(ArgusLogCallback callback, void* user) noexcept {
    nostd::lock(&g_lock);
    g_logger = {.callback = callback,
                .user     = callback != nullptr ? user : nullptr};
    argus::log::set_custom_logger(callback != nullptr ? &c_thunk : nullptr);
    nostd::unlock(&g_lock);
}

void argus_log_reset_custom(void) noexcept {
    argus_log_set_custom(nullptr, nullptr);
}

bool argus_log_has_custom(void) noexcept {
    return argus::log::get_custom_logger() == &c_thunk;
}

void argus_log(ArgusLogLevel level, const char* message) noexcept {
    NOSTD_ASSERT(message != nullptr);
    argus::log::log(static_cast<argus::log::Level>(level), message);
}

void argus_log_trace(const char* message) noexcept {
    NOSTD_ASSERT(message != nullptr);
    argus::log::trace(message);
}

void argus_log_debug(const char* message) noexcept {
    NOSTD_ASSERT(message != nullptr);
    argus::log::debug(message);
}

void argus_log_info(const char* message) noexcept {
    NOSTD_ASSERT(message != nullptr);
    argus::log::info(message);
}

void argus_log_warn(const char* message) noexcept {
    NOSTD_ASSERT(message != nullptr);
    argus::log::warn(message);
}

void argus_log_error(const char* message) noexcept {
    NOSTD_ASSERT(message != nullptr);
    argus::log::error(message);
}

void argus_log_critical(const char* message) noexcept {
    NOSTD_ASSERT(message != nullptr);
    argus::log::critical(message);
}

void argus_logf(ArgusLogLevel level, const char* fmt, ...) noexcept {
    va_list args;
    va_start(args, fmt);
    v_log(static_cast<argus::log::Level>(level), fmt, args);
    va_end(args);
}

void argus_log_tracef([[maybe_unused]] const char* fmt, ...) noexcept {
#ifndef NDEBUG
    va_list args;
    va_start(args, fmt);
    v_log(argus::log::Level::TRACE, fmt, args);
    va_end(args);
#endif
}

void argus_log_debugf([[maybe_unused]] const char* fmt, ...) noexcept {
#ifndef NDEBUG
    va_list args;
    va_start(args, fmt);
    v_log(argus::log::Level::DEBUG, fmt, args);
    va_end(args);
#endif
}

void argus_log_infof(const char* fmt, ...) noexcept {
    va_list args;
    va_start(args, fmt);
    v_log(argus::log::Level::INFO, fmt, args);
    va_end(args);
}

void argus_log_warnf(const char* fmt, ...) noexcept {
    va_list args;
    va_start(args, fmt);
    v_log(argus::log::Level::WARN, fmt, args);
    va_end(args);
}

void argus_log_errorf(const char* fmt, ...) noexcept {
    va_list args;
    va_start(args, fmt);
    v_log(argus::log::Level::ERROR_LEVEL, fmt, args);
    va_end(args);
}

void argus_log_criticalf(const char* fmt, ...) noexcept {
    va_list args;
    va_start(args, fmt);
    v_log(argus::log::Level::CRITICAL, fmt, args);
    va_end(args);
}
}
