#include <nostd/io.hpp>
#include <nostd/native.hpp>
#include <nostd/platform.hpp>

#include "check.hpp"

#if NOSTD_OS_WINDOWS
#include <windows.h>
#else
#include <unistd.h>
#endif

using namespace nostd;

void test_io() {
    constexpr String_View text = "io\n";
    static_assert(text[0] == 'i');
    CHECK(try_get(text, 1) == text.data + 1);
    CHECK(try_get(text, text.size) == nullptr);
    CHECK(write_stdout("io\n") == 3);
    String_View empty{};
    empty.size = 1;
    CHECK(write_stdout(empty) == 0);
    CHECK(flush_stdout());
    CHECK(flush_stderr());

#if NOSTD_OS_WINDOWS
    const native::File_Handle out = get_native_handle(STDOUT);
    CHECK(out != nullptr);
    CHECK(out != native::INVALID_HANDLE);
    const bool cleared = SetStdHandle(STD_OUTPUT_HANDLE, nullptr) != 0;
    CHECK(cleared);
    if (!cleared) {
        return;
    }
    CHECK(!flush_stdout());
    CHECK(SetStdHandle(STD_OUTPUT_HANDLE, out) != 0);
#else
    const native::File_Handle out = get_native_handle(STDOUT);
    const int saved               = ::dup(out);
    CHECK(saved >= 0);
    if (saved < 0) {
        return;
    }
    CHECK(::close(out) == 0);
    CHECK(!flush_stdout());
    CHECK(::dup2(saved, out) == out);
    CHECK(::close(saved) == 0);
#endif
    CHECK(flush_stdout());
}
