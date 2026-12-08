#pragma once

namespace test {

void report_failure(const char *expression, const char *file, int line) noexcept;

} // namespace test

#define CHECK(condition)                                                   \
    do {                                                                   \
        if (!static_cast<bool>(condition)) [[unlikely]] {                   \
            ::test::report_failure(#condition, __FILE__, __LINE__);         \
        }                                                                  \
    } while (false)
