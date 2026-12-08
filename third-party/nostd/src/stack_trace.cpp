#include <nostd/stack_trace.hpp>

#include <nostd/bit.hpp>
#include <nostd/panic.hpp>
#include <nostd/string.hpp>
#include <nostd/string_view.hpp>

namespace nostd {

namespace {

template <typename... Args>
void append_format(String *text, Identity<Format_String<Args...>> fmt, const Args &...args) noexcept {
    if (format_append(text, fmt, args...) != Format_Error::NONE) [[unlikely]] {
        NOSTD_PANIC("Stack trace formatting failed!");
    }
}

void append_frame(String *text, void *address) noexcept {
    const Stack_Frame_Info info = describe_stack_frame(address);
    append_format(text, "  %", as_hex(reinterpret_cast<uptr>(address)));
    if (!is_empty(info.function)) {
        append_format(text, " % +%", info.function, as_hex(static_cast<u64>(info.offset)));
    } else if (info.offset != 0) {
        append_format(text, " +%", as_hex(static_cast<u64>(info.offset)));
    }
    if (!is_empty(info.module)) {
        append_format(text, " (%)", info.module);
    }
    if (info.line != 0 && !is_empty(info.file)) {
        append_format(text, " %:%", info.file, info.line);
    }
    append(text, '\n');
}

} // namespace

String to_string(const Stack_Trace &trace, Allocator allocator) noexcept {
    String text{};
    init(&text, allocator);
    if (trace.count == 0) {
        append(&text, "(empty stack)\n");
        return text;
    }

    for (void *frame : trace) {
        append_frame(&text, frame);
    }
    return text;
}

} // namespace nostd
