#include <nostd/source_code_location.hpp>

#include "check.hpp"

using namespace nostd;

void test_source_code_location() {
    constexpr Source_Code_Location here = get_current_source_code_location();
    CHECK(here.line == __LINE__ - 1);
    CHECK(here.file != nullptr);
    CHECK(here.function != nullptr);
}
