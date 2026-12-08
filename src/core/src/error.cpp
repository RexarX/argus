#include <argus/error.hpp>

#include <argus/detail/nostd_types.hpp>
#include <argus/log.hpp>

#include <nostd/algorithm.hpp>
#include <nostd/math.hpp>
#include <nostd/mem/common.hpp>
#include <nostd/string_view.hpp>

namespace argus {

namespace {

thread_local char g_message[512]  = {};
thread_local usize g_message_size = 0;

}

Error fail(Error error, nostd::String_View message) noexcept {
    g_message_size = nostd::min(message.size, sizeof(g_message) - 1);
    nostd::move_memory(g_message, message.data, g_message_size);
    g_message[g_message_size] = '\0';
    log::error("%: %", to_string(error), message);
    return error;
}

nostd::String_View last_error_message() noexcept {
    return nostd::create_string_view(g_message, g_message_size);
}

}
