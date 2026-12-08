#pragma once

#include <nostd/types.hpp>

namespace nostd {

// GCC has no __builtin_COLUMN().
#if defined(__clang__) || defined(_MSC_VER)
#define NOSTD_SOURCE_CODE_LOCATION_COLUMN() __builtin_COLUMN()
#elif defined(__GNUC__)
#define NOSTD_SOURCE_CODE_LOCATION_COLUMN() 0
#else
#error "nostd::Source_Code_Location: unsupported compiler"
#endif

// Longest text produced for one source location, including the trailing '\0'.
constexpr usize SOURCE_LOCATION_TEXT_CAPACITY = 512;

struct Source_Code_Location {
    const char* file     = nullptr;
    u32 line             = 0;
    u32 column           = 0;
    const char* function = nullptr;
};

[[nodiscard]] constexpr Source_Code_Location get_current_source_code_location(
        const char* file     = __builtin_FILE(),
        u32 line             = __builtin_LINE(),
        u32 column           = NOSTD_SOURCE_CODE_LOCATION_COLUMN(),
        const char* function = __builtin_FUNCTION()) noexcept {
    return {.file = file, .line = line, .column = column, .function = function};
}

} // namespace nostd
