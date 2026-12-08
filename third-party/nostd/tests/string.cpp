#include <nostd/mem/arena.hpp>
#include <nostd/mem/bump.hpp>
#include <nostd/mem/temporary_storage.hpp>
#include <nostd/string.hpp>

#include "check.hpp"

using namespace nostd;

consteval bool comptime_static_string() noexcept {
    Static_String<8> fixed{};
    if (!try_append(&fixed, "hi")) return false;
    if (try_get(&fixed, 0) == nullptr || *try_get(&fixed, 0) != 'h' || try_get(fixed, fixed.size) != nullptr) return false;
    append(&fixed, to_string_view(fixed));
    if (!(fixed == "hihi")) return false;
    insert(&fixed, 1, "c");
    if (!(fixed == "hcihi")) return false;
    clear(&fixed);
    append(&fixed, "hihi");
    insert(&fixed, 1, to_string_view(fixed));
    if (!(fixed == "hhihiihi") || fixed.data[fixed.size] != '\0') return false;

    clear(&fixed);
    append(&fixed, "ab");
    if (!try_append(&fixed, create_string_view(fixed.data + 1, 2))) return false;
    if (fixed.size != 4 || fixed.data[0] != 'a' || fixed.data[1] != 'b' || fixed.data[2] != 'b' || fixed.data[3] != '\0') {
        return false;
    }

    clear(&fixed);
    append(&fixed, "aba");
    if (replace_all(&fixed, "a", "A") != 2 || !(fixed == "AbA")) return false;
    if (format_append(&fixed, "=%", 3) != Format_Error::NONE || !(fixed == "AbA=3")) return false;
    return true;
}

#if NOSTD_HAS_CONSTEXPR_ALLOCATION
consteval bool comptime_string() noexcept {
    String text{};
    append(&text, "hello");
    if (!(text == "hello") || text.data[text.size] != '\0') return false;
    if (try_get(&text, 0) == nullptr || *try_get(&text, 0) != 'h' || try_get(text, text.size) != nullptr) return false;
    append(&text, '!');
    if (!(text == "hello!")) return false;
    append(&text, to_string_view(text));
    if (!(text == "hello!hello!") || text.data[text.size] != '\0') return false;
    insert(&text, 5, "??");
    if (!begins_with(to_string_view(text), "hello??")) return false;
    remove(&text, 5, 2);
    truncate(&text, 5);
    if (!(text == "hello") || text.data[text.size] != '\0') return false;
    shrink_to_fit(&text);
    if (text.capacity != 5 || !(text == "hello") || text.data[text.size] != '\0') return false;
    if (replace_all(&text, "l", "L") != 2 || !(text == "heLLo")) return false;
    if (replace_all(&text, to_string_view(text), "x") != 1 || !(text == "x")) return false;
    clear(&text);
    append_code_point(&text, 0xE9u);
    if (text.size != 2) return false;
    if (static_cast<u8>(text.data[0]) != 0xC3u || static_cast<u8>(text.data[1]) != 0xA9u) return false;
    destroy(&text);

    String copied = create_string("copied");
    if (!(copied == "copied")) return false;
    destroy(&copied);

    String_View parts[] = {"a", "b", "c"};
    String joined       = join(create_slice(parts, 3), String_View{", "});
    const bool joined_ok = joined == "a, b, c" && joined.data[joined.size] == '\0';
    destroy(&joined);
    if (!joined_ok) return false;

    Static_String<8> aliased{};
    append(&aliased, "aba");
    if (replace_all(&aliased, to_string_view(aliased), "x") != 1 || !(aliased == "x")) return false;
    return true;
}
#endif

namespace {

bool accepts_view(String_View view) {
    return view == "hello";
}

} // namespace

void test_string() {
    CHECK(comptime_static_string());
#if NOSTD_HAS_CONSTEXPR_ALLOCATION
    CHECK(comptime_string());
#endif
    String text{};
    append(&text, "hello");
    CHECK(text.size == 5);
    CHECK(text.capacity == STRING_MIN_CAPACITY);
    CHECK(text.data[text.size] == '\0');
    CHECK(is_valid(text.allocator));
    CHECK(text == "hello");
    CHECK(count(text, 'l') == 2);
    CHECK(count(text, 'z') == 0);
    String same = create_string("hello");
    CHECK(text == same);
    destroy(&same);
    CHECK(accepts_view(text));
    String_View view = text;
    CHECK(view == "hello");
    CHECK(begins_with(to_string_view(text), "hel"));
    CHECK(find_index(to_string_view(text), "ll").found);

    append(&text, '!');
    CHECK(text == "hello!");
    CHECK(text.data[text.size] == '\0');
    append(&text, to_string_view(text));
    CHECK(text == "hello!hello!");
    CHECK(text.data[text.size] == '\0');

    insert(&text, 5, "??");
    CHECK(begins_with(to_string_view(text), "hello??"));
    remove(&text, 5, 2);
    CHECK(begins_with(to_string_view(text), "hello!"));
    truncate(&text, 5);
    CHECK(text == "hello");
    CHECK(text.data[text.size] == '\0');

    CHECK(replace_all(&text, "l", "L") == 2);
    CHECK(text == "heLLo");
    CHECK(replace_all(&text, "LL", "ll") == 1);
    CHECK(text == "hello");
    CHECK(replace_all(&text, "h", "hh") == 1);
    CHECK(text == "hhello");
    CHECK(replace_all(&text, "z", "qq") == 0);
    CHECK(text == "hhello");
    CHECK(replace_all(&text, "ll", "") == 1);
    CHECK(text == "hheo");
    clear(&text);
    append(&text, "aaa");
    CHECK(replace_all(&text, "a", "bb") == 3);
    CHECK(text == "bbbbbb");
    CHECK(text.data[text.size] == '\0');
    CHECK(replace_all(&text, to_string_view(text), "x") == 1);
    CHECK(text == "x");

    clear(&text);
    append_code_point(&text, 0xE9u);
    CHECK(text.size == 2);
    CHECK(static_cast<u8>(text.data[0]) == 0xC3u);
    CHECK(static_cast<u8>(text.data[1]) == 0xA9u);
    CHECK(text.data[text.size] == '\0');

    String_View parts[] = {"a", "b", "c"};
    String joined = join(create_slice(parts, 3), String_View{", "});
    CHECK(joined == "a, b, c");
    CHECK(joined.data[joined.size] == '\0');
    destroy(&joined);

    String formatted = format_string(get_allocator(), "value %", 42);
    CHECK(formatted == "value 42");
    CHECK(formatted.data[formatted.size] == '\0');
    CHECK(format_append(&formatted, "!") == Format_Error::NONE);
    CHECK(formatted == "value 42!");
    destroy(&formatted);

    String again = create_string("copied");
    CHECK(again == "copied");
    destroy(&again);
    destroy(&text);

    Arena arena{};
    Arena_Options options{};
    options.initial_capacity = 4096;
    init(&arena, options);
    String on_arena{};
    init(&on_arena, to_allocator(&arena), 4);
    append(&on_arena, "abcd");
    append(&on_arena, "ef");
    CHECK(on_arena == "abcdef");
    CHECK(on_arena.data[on_arena.size] == '\0');
    destroy(&on_arena);
    destroy(&arena);

    Arena fixed{};
    Arena_Options fixed_options{};
    fixed_options.initial_capacity = 64;
    fixed_options.max_capacity     = 64;
    fixed_options.growth           = Arena_Growth::FIXED;
    init(&fixed, fixed_options);
    String tight{};
    init_with_allocator(&tight, to_allocator(&fixed));
    CHECK(try_reserve(&tight, 4));
    char *kept = tight.data;
    CHECK(kept != nullptr && kept[0] == '\0');
    CHECK(!try_reserve(&tight, 128));
    CHECK(tight.data == kept);
    CHECK(tight.capacity == 4);
    destroy(&tight);
    destroy(&fixed);

    String fitted = create_string("hello");
    reserve(&fitted, 32);
    CHECK(fitted.capacity >= 32);
    truncate(&fitted, 2);
    shrink_to_fit(&fitted);
    CHECK(fitted.capacity == 2);
    CHECK(fitted == "he");
    CHECK(fitted.data[fitted.size] == '\0');
    char *fitted_data = fitted.data;
    shrink_to_fit(&fitted);
    CHECK(fitted.data == fitted_data);
    clear(&fitted);
    shrink_to_fit(&fitted);
    CHECK(fitted.data == nullptr);
    CHECK(fitted.capacity == 0);
    append(&fitted, "z");
    CHECK(fitted == "z");
    CHECK(fitted.data[fitted.size] == '\0');
    destroy(&fitted);

    alignas(char) u8 blocked_storage[8];
    Bump blocked_bump{};
    init(&blocked_bump, blocked_storage, sizeof(blocked_storage));
    String blocked{};
    init_with_allocator(&blocked, to_allocator(&blocked_bump));
    CHECK(try_reserve(&blocked, 4));
    append(&blocked, "ab");
    CHECK(allocate_array<char>(to_allocator(&blocked_bump), 3) != nullptr);
    char *blocked_data = blocked.data;
    CHECK(!try_shrink_to_fit(&blocked));
    CHECK(blocked.data == blocked_data);
    CHECK(blocked.capacity == 4);
    CHECK(blocked == "ab");
    CHECK(blocked.data[blocked.size] == '\0');
    destroy(&blocked);

    {
        NOSTD_TEMPORARY_SCOPE();
        String scratch = format_string(get_temporary_allocator(), "n=%", 7);
        CHECK(scratch == "n=7");
        destroy(&scratch);
    }
    destroy_temporary_storage();

    Static_String<4> fixed_text{};
    CHECK(is_empty(fixed_text));
    CHECK(try_append(&fixed_text, "hi"));
    CHECK(fixed_text == "hi");
    CHECK(fixed_text.data[fixed_text.size] == '\0');
    CHECK(try_append(&fixed_text, '!'));
    CHECK(!try_append(&fixed_text, "yz"));
    CHECK(fixed_text.size == 3);
    CHECK(fixed_text == "hi!");
    CHECK(count(fixed_text, 'i') == 1);
    CHECK(is_full(fixed_text) == false);
    CHECK(try_append(&fixed_text, '?'));
    CHECK(is_full(fixed_text));
    CHECK(!try_append(&fixed_text, 'x'));
    CHECK(fixed_text.data[fixed_text.size] == '\0');

    String_View fixed_view = fixed_text;
    CHECK(fixed_view == "hi!?");
    CHECK(accepts_view(Static_String<5>{}) == false);
    clear(&fixed_text);
    append(&fixed_text, "ab");
    CHECK(replace_all(&fixed_text, "a", "A") == 1);
    CHECK(fixed_text == "Ab");
    insert(&fixed_text, 1, "c");
    CHECK(fixed_text == "Acb");
    remove(&fixed_text, 1, 1);
    CHECK(fixed_text == "Ab");
    truncate(&fixed_text, 1);
    CHECK(fixed_text == "A");
    CHECK(fixed_text.data[1] == '\0');

    Static_String<8> wide{};
    CHECK(format_append(&wide, "n=%", 3) == Format_Error::NONE);
    CHECK(wide == "n=3");
    CHECK(format_append(&wide, " too long for this buffer") == Format_Error::TRUNCATED);
    CHECK(wide.size == 8);
    CHECK(wide.data[wide.size] == '\0');

    Array<String_View> pieces = split(String_View{"a,,b"}, ',');
    CHECK(pieces.size == 3);
    CHECK(pieces[0] == "a" && is_empty(pieces[1]) && pieces[2] == "b");
    destroy(&pieces);

    Array<String_View> words = split(String_View{"Apple and Banana and Cake"}, String_View{" and "});
    CHECK(words.size == 3);
    CHECK(words[0] == "Apple" && words[1] == "Banana" && words[2] == "Cake");
    destroy(&words);

    Array<String_View> empty_split = split(String_View{}, ',');
    CHECK(empty_split.size == 1 && is_empty(empty_split[0]));
    destroy(&empty_split);

    String endings = create_string("a\r\nb\rc\n");
    normalize_line_endings(&endings);
    CHECK(endings == "a\nb\nc\n");
    destroy(&endings);

    Static_String<16> static_endings{};
    append(&static_endings, "a\r\nb\r");
    normalize_line_endings(&static_endings);
    CHECK(static_endings == "a\nb\n");
    CHECK(static_endings.data[static_endings.size] == '\0');
}
