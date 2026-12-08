#include <nostd/chars.hpp>

#include "check.hpp"

using namespace nostd;

void test_chars() {
    CHECK(to_upper('z') == 'Z');
    CHECK(to_upper('Z') == 'Z');
    CHECK(to_upper('@') == '@');
    CHECK(to_lower('A') == 'a');
    CHECK(to_lower('[') == '[');

    CHECK(is_lower('a') && !is_lower('A'));
    CHECK(is_upper('Z') && !is_upper('z'));
    CHECK(is_alpha('Z') && !is_alpha('@') && !is_alpha('0'));
    CHECK(is_hex_digit('f') && is_hex_digit('F') && is_hex_digit('0'));
    CHECK(!is_hex_digit('g') && !is_hex_digit('G') && !is_hex_digit('_'));
    CHECK(!is_alnum('_'));
    CHECK(is_space('\n') && !is_space('\v'));
    CHECK(is_print('~') && !is_print('\x7f'));
}
