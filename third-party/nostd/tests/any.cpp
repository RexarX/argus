#include <nostd/any.hpp>

#include <nostd/assert.hpp>
#include <nostd/panic.hpp>
#include <nostd/source_code_location.hpp>
#include <nostd/string_view.hpp>
#include <nostd/type_info.hpp>

#include "check.hpp"

using namespace nostd;

const Type_Info *get_s32_type_info_from_other_tu() noexcept {
    return get_type_info<s32>();
}

namespace {

void work() {}

bool g_assert_called = false;
bool g_panic_called  = false;
String_View g_panic_message;

bool on_assert(
        const char *expression,
        usize expression_size,
        const char *message,
        usize message_size,
        const Source_Code_Location &location) noexcept {
    (void)expression;
    (void)expression_size;
    (void)message;
    (void)message_size;
    (void)location;
    g_assert_called = true;
    return false;
}

bool on_panic(const char *message, usize message_size, const Source_Code_Location &location) noexcept {
    (void)location;
    g_panic_called  = true;
    g_panic_message = create_string_view(message, message_size);
    return false;
}

} // namespace

static s32 stored_number = 11;
constexpr Any stored_any{&stored_number};
static_assert(sizeof(Any) == sizeof(void *) + sizeof(const Type_Info *));

constexpr Any pass_any(Any any) noexcept {
    return any;
}

constexpr bool holds_s32(const Any &any) noexcept {
    return is_type<s32>(any);
}

constexpr bool any_values_work() noexcept {
    if (stored_any.info != get_type_info<s32>()) return false;
    if (stored_any.info->type != Type_Info_Tag::INTEGER) return false;
    if (stored_any.ptr != static_cast<void *>(&stored_number)) return false;
    if (!is_type<s32>(stored_any)) return false;
    if (is_type<const s32>(stored_any)) return false;
    if (is_type<f32>(stored_any)) return false;
    if (is_empty(stored_any)) return false;
    if (!is_empty(Any{})) return false;
    if (!(Any{} == Any{})) return false;
    if (stored_any != create_any(&stored_number)) return false;
    if (stored_any == Any{}) return false;
    if (!(stored_any == stored_any)) return false;
    if (stored_any != stored_any) return false;
    if (pass_any(&stored_number) != stored_any) return false;
    if (!holds_s32(&stored_number)) return false;
    if (!requires(s32 *pointer) { pass_any(pointer); }) return false;
    if (!requires(const Any &any) { pass_any(any); }) return false;

    if (!Is_Any_Value<s32>) return false;
    if (!Is_Any_Value<const s32>) return false;
    if (!Is_Any_Value<volatile s32>) return false;
    if (!Is_Any_Value<s32[3]>) return false;
    if (!Is_Any_Value<s32 *>) return false;
    if (!Is_Any_Value<void (*)()>) return false;
    if (Is_Any_Value<void>) return false;
    if (Is_Any_Value<const void>) return false;
    if (Is_Any_Value<s32 &>) return false;
    if (Is_Any_Value<decltype(work)>) return false;
    if (!requires(s32 *pointer) { Any{pointer}; }) return false;
    if (!requires(s32 value) { Any{&value}; }) return false;
    if (!requires(s32 (&values)[2]) { Any{&values}; }) return false;
    if (!requires(const Any &value) { Any{value}; }) return false;
    if (!__is_trivially_copyable(Any)) return false;
    if (!Is_Hashable<Any>) return false;
    return true;
}

void test_any() {
    CHECK(any_values_work());
    s32 value = 4;
    Any any   = &value;
    CHECK(any.ptr == &value);
    CHECK(pass_any(&value) == any);
    CHECK(holds_s32(&value));
    CHECK(is_type<s32>(any));
    CHECK(any.info == get_type_info<s32>());
    CHECK(!is_empty(any));

    s32 *number = try_cast<s32>(any);
    CHECK(number == &value);
    *number = 9;
    CHECK(value == 9);
    CHECK(cast<s32>(any) == &value);

    CHECK(try_cast<const s32>(any) == nullptr);

    s32 other = 4;
    CHECK(Any{&value} != Any{&other});
    CHECK(hash(any) == hash(Any{&value}));
    CHECK(hash(any) == hash_fields(any.ptr, any.info->index));

    Any punned  = any;
    punned.info = get_type_info<f32>();
    CHECK(punned != any);
    CHECK(!is_type<s32>(punned));
    Type_Info colliding_info = *punned.info;
    colliding_info.name      = any.info->name;
    colliding_info.index     = any.info->index;
    punned.info              = &colliding_info;
    CHECK(punned == any);
    CHECK(hash(punned) == hash(any));
    CHECK(!is_type<s32>(punned));
    CHECK(try_cast<s32>(punned) == nullptr);

    f32 wrong     = 1.0f;
    Any wrong_any = Any{&wrong};
    CHECK(try_cast<s32>(wrong_any) == nullptr);
    CHECK(!is_type<s32>(wrong_any));
    CHECK(is_type<f32>(wrong_any));

    const s32 constant = 6;
    Any const_any{&constant};
    CHECK(is_type<const s32>(const_any));
    CHECK(!is_type<s32>(const_any));
    const s32 *constant_out = try_cast<const s32>(const_any);
    CHECK(constant_out == &constant);
    CHECK(*constant_out == 6);
    CHECK(try_cast<s32>(const_any) == nullptr);

    volatile s32 volatile_number = 8;
    Any volatile_any{&volatile_number};
    CHECK(is_type<volatile s32>(volatile_any));
    volatile s32 *volatile_out = try_cast<volatile s32>(volatile_any);
    CHECK(volatile_out == &volatile_number);
    CHECK(*volatile_out == 8);
    CHECK(try_cast<s32>(volatile_any) == nullptr);

    s32 values[3] = {1, 2, 3};
    Any array_any = &values;
    CHECK(pass_any(&values) == array_any);
    CHECK(is_type<s32[3]>(array_any));
    s32 (*array_out)[3] = try_cast<s32[3]>(array_any);
    CHECK(array_out == &values);
    CHECK((*array_out)[2] == 3);
    CHECK(try_cast<s32>(array_any) == nullptr);

    // `pointer` is the address of an s32. `&pointer` is the pointer object.
    s32 *pointer = &value;
    Any pointee{pointer};
    Any pointer_object{&pointer};
    CHECK(is_type<s32>(pointee));
    CHECK(is_type<s32 *>(pointer_object));
    s32 *as_int = try_cast<s32>(pointee);
    CHECK(as_int == pointer);
    s32 **as_pointer = try_cast<s32 *>(pointer_object);
    CHECK(as_pointer == &pointer);
    CHECK(try_cast<s32 *>(pointee) == nullptr);

    void (*fn)() = work;
    Any fn_any{&fn};
    CHECK(is_type<void (*)()>(fn_any));
    void (**fn_out)() = try_cast<void (*)()>(fn_any);
    CHECK(fn_out == &fn);
    CHECK(*fn_out == work);

    struct Widget {
        s32 value;
    };
    Widget widget{3};
    Any widget_any{&widget};
    Widget *widget_out = try_cast<Widget>(widget_any);
    CHECK(widget_out == &widget);
    widget_out->value = 12;
    CHECK(widget.value == 12);

    enum class Color : u8 { RED, BLUE };
    auto color = Color::BLUE;
    Any color_any{&color};
    CHECK(is_type<Color>(color_any));
    Color *color_out = try_cast<Color>(color_any);
    CHECK(color_out == &color);
    CHECK(*color_out == Color::BLUE);

    reset(&any);
    CHECK(is_empty(any));
    CHECK(any.ptr == nullptr);
    CHECK(any.info == nullptr);
    CHECK(any == Any{});
    CHECK(hash(any) == hash_fields(static_cast<void *>(nullptr), Type_Index{}));
    CHECK(try_cast<s32>(any) == nullptr);

    Assertion_Handler previous_assert = get_assertion_handler();
    Panic_Handler previous_panic      = get_panic_handler();
    set_assertion_handler(on_assert);
    set_panic_handler(on_panic);

    g_assert_called = false;
    g_panic_called  = false;
    Any null_any    = create_any(static_cast<s32 *>(nullptr));
    CHECK(null_any.ptr == nullptr);
    CHECK(is_type<s32>(null_any));
    CHECK(!g_panic_called);
#if NOSTD_ASSERTIONS_ENABLED
    CHECK(g_assert_called);
#else
    CHECK(!g_assert_called);
#endif

    g_assert_called = false;
    g_panic_called  = false;
    CHECK(cast<s32>(wrong_any) == nullptr);
    CHECK(g_panic_called);
    CHECK(g_panic_message == "Any cast type mismatch!");
#if NOSTD_ASSERTIONS_ENABLED
    CHECK(g_assert_called);
#else
    CHECK(!g_assert_called);
#endif

    set_assertion_handler(previous_assert);
    set_panic_handler(previous_panic);
}
