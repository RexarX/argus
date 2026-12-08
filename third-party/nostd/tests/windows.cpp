#include <nostd/mem/temporary_storage.hpp>
#include <nostd/native.hpp>
#include <nostd/string_view.hpp>
#include <nostd/time.hpp>

#include "check.hpp"

using namespace nostd;

#if NOSTD_OS_WINDOWS

static_assert(system_time_from_file_time(11644473600ull * 10000000ull).nanoseconds == 0);
static_assert(system_time_from_file_time(11644473600ull * 10000000ull + 1).nanoseconds == 100);

#endif

void test_windows() {
#if NOSTD_OS_WINDOWS
    NOSTD_TEMPORARY_SCOPE();

    const windows::Native_Path short_path = windows::to_native_path("a");
    CHECK(short_path.size == 1);
    CHECK(short_path.data[0] == 'a');
    CHECK(short_path.data[1] == 0);

    char letters[windows::LONG_PATH];
    for (usize index = 0; index < windows::LONG_PATH; index += 1) {
        letters[index] = 'a';
    }
    const windows::Native_Path long_path =
            windows::to_native_path(create_string_view(letters, windows::LONG_PATH));
    CHECK(long_path.size >= 4);
    CHECK(long_path.data[0] == '\\');
    CHECK(long_path.data[1] == '\\');
    CHECK(long_path.data[2] == '?');
    CHECK(long_path.data[3] == '\\');

    const wchar units[]       = {0x0444, 0x0430, 0x0439, 0x043B};
    const String_View decoded = windows::utf16_to_utf8(units, 4);
    CHECK(decoded == "\xD1\x84\xD0\xB0\xD0\xB9\xD0\xBB");
#endif
}
