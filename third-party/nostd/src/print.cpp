#include <nostd/print.hpp>

#include <nostd/platform.hpp>
#include <nostd/types.hpp>
#include <nostd/unicode.hpp>

namespace nostd {

namespace {

constexpr usize TEXT_CHUNK = 1024;

[[nodiscard]] constexpr bool is_output(Standard_Stream stream) noexcept {
    return stream == STDOUT || stream == STDERR;
}

#if NOSTD_OS_WINDOWS

struct Text_Chunk {
    Standard_Stream stream = STDOUT;
    wchar data[TEXT_CHUNK] = {};
    usize size             = 0;
};

void chunk_flush(Text_Chunk *chunk) noexcept {
    if (chunk->size == 0) return;
    write_wide(chunk->stream, chunk->data, chunk->size);
    chunk->size = 0;
}

void chunk_code_point(Text_Chunk *chunk, u32 code_point) noexcept {
    char16 encoded[2];
    const usize count = encode_utf16(code_point, Slice<char16>{encoded, 2});
    if (count == 0) return;
    if (chunk->size + count > TEXT_CHUNK) chunk_flush(chunk);
    for (usize index = 0; index < count; index += 1) {
        chunk->data[chunk->size] = static_cast<wchar>(encoded[index]);
        chunk->size += 1;
    }
}

#else

struct Text_Chunk {
    Standard_Stream stream = STDOUT;
    char data[TEXT_CHUNK]  = {};
    usize size             = 0;
};

void chunk_flush(Text_Chunk *chunk) noexcept {
    if (chunk->size == 0) return;
    write(chunk->stream, chunk->data, chunk->size);
    chunk->size = 0;
}

void chunk_code_point(Text_Chunk *chunk, u32 code_point) noexcept {
    char encoded[4];
    const usize count = encode_utf8(code_point, Slice<char>{encoded, 4});
    if (count == 0) return;
    if (chunk->size + count > TEXT_CHUNK) chunk_flush(chunk);
    for (usize index = 0; index < count; index += 1) {
        chunk->data[chunk->size] = encoded[index];
        chunk->size += 1;
    }
}

#endif

template <typename Unit, typename Decode>
void transcode(Standard_Stream stream, const Unit *data, usize size, Decode decode) noexcept {
    Text_Chunk chunk{};
    chunk.stream = stream;
    usize cursor = 0;
    while (cursor < size) {
        chunk_code_point(&chunk, decode(data, size, &cursor));
    }
    chunk_flush(&chunk);
}

} // namespace

void print_utf8(Standard_Stream stream, String_View8 text) noexcept {
    NOSTD_ASSERT(is_output(stream));
    if (is_empty(text)) return;
    const char *bytes = reinterpret_cast<const char *>(text.data);
    write(stream, create_string_view(bytes, text.size));
}

void print_utf16(Standard_Stream stream, String_View16 text) noexcept {
    NOSTD_ASSERT(is_output(stream));
    if (is_empty(text)) return;
    transcode(stream, text.data, text.size, [](const char16 *data, usize size, usize *cursor) noexcept {
        const Decoded decoded = decode_utf16(Slice<const char16>{data + *cursor, size - *cursor});
        *cursor += decoded.size == 0 ? 1 : decoded.size;
        return decoded.code_point;
    });
}

void print_utf32(Standard_Stream stream, String_View32 text) noexcept {
    NOSTD_ASSERT(is_output(stream));
    if (is_empty(text)) return;
    transcode(stream, text.data, text.size, [](const char32 *data, usize, usize *cursor) noexcept {
        const u32 unit = static_cast<u32>(data[*cursor]);
        *cursor += 1;
        return sanitize_scalar(unit);
    });
}

void print_wchar(Standard_Stream stream, String_ViewW text) noexcept {
    NOSTD_ASSERT(is_output(stream));
    if (is_empty(text)) return;

#if NOSTD_OS_WINDOWS
    write_wide(stream, text.data, text.size);
#else
    if constexpr (sizeof(wchar) == sizeof(char16)) {
        transcode(stream, reinterpret_cast<const char16 *>(text.data), text.size,
                [](const char16 *data, usize size, usize *cursor) noexcept {
            const Decoded decoded = decode_utf16(Slice<const char16>{data + *cursor, size - *cursor});
            *cursor += decoded.size == 0 ? 1 : decoded.size;
            return decoded.code_point;
        });
    } else {
        transcode(stream, text.data, text.size, [](const wchar *data, usize, usize *cursor) noexcept {
            const u32 unit = static_cast<u32>(data[*cursor]);
            *cursor += 1;
            return sanitize_scalar(unit);
        });
    }
#endif
}

} // namespace nostd
