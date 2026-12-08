#include <nostd/string_view.hpp>

#include "check.hpp"

using namespace nostd;

void test_string_view() {
    String_View text = "testing a thing";
    CHECK(text[0] == 't');
    CHECK(try_get(text, 0) != nullptr && *try_get(text, 0) == 't');
    CHECK(try_get(text, text.size) == nullptr);
    CHECK(text[text.size - 1] == 'g');
    const char *data = text.data;
    advance(&text, 1);
    CHECK(text == "esting a thing");
    CHECK(text.data == data + 1);
    retract(&text, 1);
    CHECK(text == "esting a thin");
    CHECK(text.data == data + 1);

    text = "testing a thing";
    const Find_Index first_t = find_index(text, 't', 1);
    CHECK(first_t.found && first_t.index == 3);
    const Find_Index last_t = find_index_from_right(text, 't');
    CHECK(last_t.found && last_t.index == 10);
    const Find_Index ing = find_index(text, "ing", 5);
    CHECK(ing.found && ing.index == 12);
    const Find_Index ing_right = find_index_from_right(text, "ing");
    CHECK(ing_right.found && ing_right.index == 12);
    const Find_Index empty_at = find_index(text, String_View{}, 2);
    CHECK(empty_at.found && empty_at.index == 2);
    const Find_Index empty_right = find_index_from_right(text, String_View{});
    CHECK(!empty_right.found);
    const Find_Index any = find_index_of_any(String_View{"Chattanooga"}, "x?to");
    CHECK(any.found && any.index == 3);
    const Find_Index any_right = find_index_of_any_from_right(String_View{"Chattanooga"}, "x?to");
    CHECK(any_right.found && any_right.index == 8);

    auto words = split_from_left(String_View{"The Perennial Philosophy"}, ' ');
    CHECK(words.found && words.left == "The" && words.right == "Perennial Philosophy");
    words = split_from_right(String_View{"The Perennial Philosophy"}, ' ');
    CHECK(words.found && words.left == "The Perennial" && words.right == "Philosophy");

    auto missed = split_from_left(String_View{"abc"}, 'z');
    CHECK(!missed.found && missed.left == "abc" && is_empty(missed.right));
    missed = split_from_right(String_View{"abc"}, 'z');
    CHECK(!missed.found && is_empty(missed.left) && missed.right == "abc");

    auto pieces = split_from_left(String_View{"Apple and Banana and Cake"}, "and");
    CHECK(pieces.found && pieces.left == "Apple " && pieces.right == " Banana and Cake");
    pieces = split_from_right(String_View{"Apple and Banana and Cake"}, "and");
    CHECK(pieces.found && pieces.left == "Apple and Banana " && pieces.right == " Cake");
    pieces = split_from_left_by_any(String_View{"Apple and Banana and Cake"}, "and");
    CHECK(pieces.found && pieces.left == "Apple " && pieces.right == "nd Banana and Cake");

    CHECK(trim(String_View{"  hi\n"}) == "hi");
    CHECK(trim(String_View{"+-+ Word -+-"}, "-+ x") == "Word");
    CHECK(stop_at_any(String_View{"Gravity's Rainbow"}, "bcdefgh") == "Gravity's Rain");

    constexpr char16 wide[] = {' ', 'A', '\n', 0};
    constexpr char16 letter[] = {'A', 0};
    CHECK(trim(String_View16{wide}) == String_View16{letter});

    CHECK(compare_nocase(String_View{"AbC"}, "abc") == 0);
    CHECK(compare_nocase(String_View{"abc"}, "AB") > 0);
    CHECK(begins_with_nocase(String_View{"Hello"}, "HE"));
    CHECK(ends_with_nocase(String_View{"Hello"}, "LO"));

    constexpr char upper_e[] = {'\xC3', '\x89', 0};
    constexpr char lower_e[] = {'\xC3', '\xA9', 0};
    CHECK(compare_nocase(String_View{upper_e}, lower_e) == 0);
    CHECK(!begins_with_nocase(String_View{"a\xC3\x89"}, upper_e));
    CHECK(ends_with_nocase(String_View{"a\xC3\x89"}, lower_e));

    int sum = 0;
    for (char unit : String_View{"ab"}) {
        sum += unit;
    }
    CHECK(sum == 'a' + 'b');
    CHECK(count(String_View{"testing a thing"}, 't') == 3);
    CHECK(count(String_View{"ab"}, 'z') == 0);
    CHECK(String_View{"ab"} != "a");
    CHECK(!(String_View{"ab"} != "ab"));

    CHECK(wildcard_match(String_View{"cat"}, "c?t"));
    CHECK(wildcard_match(String_View{"catalog"}, "c*g"));
    CHECK(wildcard_match(String_View{"frog"}, "fr[oa]g"));
    CHECK(wildcard_match(String_View{"fig"}, "f[a-z]g"));
    CHECK(wildcard_match(String_View{"fog"}, "f[!a]g"));
    CHECK(!wildcard_match(String_View{"fag"}, "f[!a]g"));
    CHECK(wildcard_match(String_View{"star"}, "*"));
    CHECK(wildcard_match(String_View{}, "*"));
    CHECK(wildcard_match(String_View{}, ""));
    CHECK(!wildcard_match(String_View{"a"}, ""));
    CHECK(wildcard_match(String_View{"[abc]"}, "[[]abc]"));
    CHECK(wildcard_match(String_View{"caf\xC3\xA9"}, "caf?"));
}
