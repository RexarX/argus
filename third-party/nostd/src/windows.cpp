#include <nostd/windows.hpp>

#include <nostd/mem/temporary_storage.hpp>
#include <nostd/panic.hpp>
#include <nostd/slice.hpp>
#include <nostd/string_view.hpp>
#include <nostd/unicode.hpp>

#include "windows_api.hpp"

namespace nostd::windows {

namespace {

[[nodiscard]] constexpr bool is_extended_path(const wchar *data, usize size) noexcept {
    return size >= 4 && data[0] == '\\' && data[1] == '\\' && data[2] == '?' && data[3] == '\\';
}

// `full` is a GetFullPathNameW result. Extended paths need \\?\ or \\?\UNC\.
// The result stays in temporary storage until rewind or destroy_temporary_storage.
[[nodiscard]] wchar *prefix_long_path(const wchar *full, usize full_size, usize *size) noexcept {
    const bool unc      = full_size >= 2 && full[0] == '\\' && full[1] == '\\';
    const usize out_len = unc ? full_size + 6 : full_size + 4;
    auto *out           = static_cast<wchar *>(allocate_temporary((out_len + 1) * sizeof(wchar)));
    if (out == nullptr) [[unlikely]] {
        NOSTD_PANIC("Temporary allocation failed!");
    }

    out[0] = '\\';
    out[1] = '\\';
    out[2] = '?';
    out[3] = '\\';
    if (unc) {
        out[4] = 'U';
        out[5] = 'N';
        out[6] = 'C';
        out[7] = '\\';
        for (usize index = 2; index < full_size; index += 1) {
            out[index + 6] = full[index];
        }
    } else {
        for (usize index = 0; index < full_size; index += 1) {
            out[index + 4] = full[index];
        }
    }

    out[out_len] = 0;
    *size        = out_len;
    return out;
}

} // namespace

Native_Path to_native_path(String_View path) noexcept {
    Native_Path native{};
    const auto encoded =
            utf8_to_utf16(create_slice(path.data, path.size), get_temporary_allocator());

    wchar *wide     = nullptr;
    usize wide_size = 0;
    if (encoded.data == nullptr) {
        wide = static_cast<wchar *>(allocate_temporary(sizeof(wchar)));
        if (wide == nullptr) [[unlikely]] {
            NOSTD_PANIC("Temporary allocation failed!");
        }
        wide[0] = 0;
    } else {
        // wchar and char16 are the same width on Windows.
        wide      = reinterpret_cast<wchar *>(encoded.data);
        wide_size = encoded.size;
    }

    native.data = wide;
    native.size = wide_size;
    if (wide_size < LONG_PATH || is_extended_path(wide, wide_size)) return native;

    const Dword needed = GetFullPathNameW(wide, 0, nullptr, nullptr);
    if (needed == 0) return native;

    auto *full = static_cast<wchar *>(allocate_temporary(needed * sizeof(wchar)));
    if (full == nullptr) [[unlikely]] {
        NOSTD_PANIC("Temporary allocation failed!");
    }
    const Dword written = GetFullPathNameW(wide, needed, full, nullptr);
    if (written == 0 || written >= needed) return native;

    native.data = prefix_long_path(full, written, &native.size);
    return native;
}

String_View utf16_to_utf8(const wchar *data, usize size) noexcept {
    if (data == nullptr || size == 0) return {};

    // wchar and char16 are the same width on Windows. char16 keeps the bits unsigned.
    const auto *units = reinterpret_cast<const char16 *>(data);
    const Encoded<char> encoded =
            ::nostd::utf16_to_utf8(create_slice(units, size), get_temporary_allocator());
    return create_string_view(encoded.data, encoded.size);
}

Dword get_last_error() noexcept {
    return GetLastError();
}

} // namespace nostd::windows

#if defined(_M_IX86) || defined(__i386__)
#define NOSTD_BCRYPT_API __stdcall
#else
#define NOSTD_BCRYPT_API
#endif

extern "C" __declspec(dllimport) long NOSTD_BCRYPT_API BCryptGenRandom(
        void *algorithm,
        unsigned char *buffer,
        unsigned long size,
        unsigned long flags);

#undef NOSTD_BCRYPT_API

#ifdef _MSC_VER
#pragma comment(lib, "bcrypt.lib")
#endif

namespace nostd::windows {

bool fill_secure_random(void *data, usize size) noexcept {
    if (size == 0) return true;
    if (data == nullptr) [[unlikely]] {
        return false;
    }

    auto *bytes = static_cast<unsigned char *>(data);
    while (size > 0) {
        const unsigned long chunk = size > 0x40000000u ? 0x40000000u : static_cast<unsigned long>(size);
        constexpr unsigned long USE_SYSTEM_PREFERRED_RNG = 0x00000002u;
        const long status = BCryptGenRandom(nullptr, bytes, chunk, USE_SYSTEM_PREFERRED_RNG);
        if (status < 0) [[unlikely]] {
            return false;
        }
        bytes += chunk;
        size -= chunk;
    }
    return true;
}

} // namespace nostd::windows
