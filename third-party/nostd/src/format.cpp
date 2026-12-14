#include <nostd/format.hpp>

#include <nostd/detail/diagnostic_format.hpp>
#include <nostd/mem/allocator.hpp>
#include <nostd/mem/temporary_storage.hpp>

namespace nostd {

usize detail::render_diagnostic_message(
        char *storage,
        usize capacity,
        Runtime_Format_String fmt,
        bool validate,
        const Diagnostic_Argument *arguments,
        usize count) noexcept {
    Format_Buffer buffer;
    init(&buffer, storage, capacity);
    if (validate) {
        check_runtime_format(&buffer, fmt.data, fmt.size, count);
    }
    format_tokens(&buffer, fmt.data, fmt.size, [&](Format_Buffer *output, usize index) noexcept {
        if (index < count) {
            arguments[index].write(output, arguments[index].value);
        } else {
            append_missing(output, index);
        }
    });
    (void)finish_format(&buffer);
    return buffer.size;
}

template <typename T>
void detail::write_diagnostic_scalar(Format_Buffer *buffer, T value) noexcept {
    format_one(buffer, value);
}

template NOSTD_API void detail::write_diagnostic_scalar(Format_Buffer *, bool) noexcept;
template NOSTD_API void detail::write_diagnostic_scalar(Format_Buffer *, s64) noexcept;
template NOSTD_API void detail::write_diagnostic_scalar(Format_Buffer *, u64) noexcept;
template NOSTD_API void detail::write_diagnostic_scalar(Format_Buffer *, f32) noexcept;
template NOSTD_API void detail::write_diagnostic_scalar(Format_Buffer *, f64) noexcept;
template NOSTD_API void detail::write_diagnostic_scalar(Format_Buffer *, Format_Error) noexcept;
template NOSTD_API void detail::write_diagnostic_scalar(Format_Buffer *, decltype(nullptr)) noexcept;
template NOSTD_API void detail::write_diagnostic_scalar(Format_Buffer *, const void *) noexcept;

template <Is_Character Char>
void detail::write_diagnostic_text(
        Format_Buffer *buffer, const volatile Char *text, usize count, bool terminated) noexcept {
    if (text == nullptr) {
        append_ascii(buffer, "null");
        return;
    }
    if (terminated) {
        while (text[count] != Char{}) {
            count += 1;
        }
    }
    for (usize index = 0; index < count; index += 1) {
        append_code_unit(buffer, text[index]);
    }
}

template NOSTD_API void detail::write_diagnostic_text(Format_Buffer *, const volatile char *, usize, bool) noexcept;
template NOSTD_API void detail::write_diagnostic_text(Format_Buffer *, const volatile char8 *, usize, bool) noexcept;
template NOSTD_API void detail::write_diagnostic_text(Format_Buffer *, const volatile char16 *, usize, bool) noexcept;
template NOSTD_API void detail::write_diagnostic_text(Format_Buffer *, const volatile char32 *, usize, bool) noexcept;
template NOSTD_API void detail::write_diagnostic_text(Format_Buffer *, const volatile wchar *, usize, bool) noexcept;

void *detail::resize_format_bytes(
        void *memory,
        usize old_size,
        usize new_size,
        usize alignment,
        bool temporary) noexcept {
    const Allocator allocator = temporary ? TEMPORARY_ALLOCATOR : get_allocator();
    return resize(allocator, memory, old_size, new_size, alignment);
}

void detail::free_format_bytes(void *memory) noexcept {
    ::nostd::free(memory);
}

} // namespace nostd
