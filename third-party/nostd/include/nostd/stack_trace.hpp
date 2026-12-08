#pragma once

#include <nostd/compiler.hpp>
#include <nostd/format.hpp>
#include <nostd/platform.hpp>
#include <nostd/string.hpp>
#include <nostd/types.hpp>

namespace nostd {

inline constexpr usize STACK_TRACE_MAX_FRAMES = 32;

// Return addresses, most recent call first. `hash` mixes the addresses so a
// memory debugger can group allocations that share a call stack.
struct Stack_Trace {
    void *frames[STACK_TRACE_MAX_FRAMES] = {};
    u32 count                            = 0;
    u64 hash                             = 0;
};

// Strings point at temporary storage and stay valid until that storage is rewound.
struct Stack_Frame_Info {
    String_View function;
    String_View file;
    u32 line     = 0;
    String_View module;
    usize offset = 0;
};

// `skip` drops frames above this function. 0 keeps the caller.
[[nodiscard]] NOSTD_NO_INLINE NOSTD_API Stack_Trace capture_stack_trace(u32 skip = 0) noexcept;

[[nodiscard]] NOSTD_API Stack_Frame_Info describe_stack_frame(void *address) noexcept;

// One line per frame, ending in a newline. An empty trace is "(empty stack)\n".
[[nodiscard]] NOSTD_API String to_string(const Stack_Trace &trace, Allocator allocator = get_allocator()) noexcept;

// Range-for walks the return addresses, most recent call first.
[[nodiscard]] constexpr void **begin(Stack_Trace &trace) noexcept {
    return trace.frames;
}

[[nodiscard]] constexpr void *const *begin(const Stack_Trace &trace) noexcept {
    return trace.frames;
}

[[nodiscard]] constexpr void **end(Stack_Trace &trace) noexcept {
    return trace.frames + trace.count;
}

[[nodiscard]] constexpr void *const *end(const Stack_Trace &trace) noexcept {
    return trace.frames + trace.count;
}

template <typename Char>
void format_one(Basic_Format_Buffer<Char> *buffer, const Stack_Trace &trace) noexcept {
    NOSTD_ASSERT(buffer != nullptr);

    String text = to_string(trace);
    for (usize index = 0; index < text.size; index += 1) {
        append(buffer, static_cast<Char>(static_cast<unsigned char>(text.data[index])));
    }
    destroy(&text);
}

} // namespace nostd
