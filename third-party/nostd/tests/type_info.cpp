#include <nostd/assert.hpp>
#include <nostd/panic.hpp>
#include <nostd/reflection.hpp>
#include <nostd/source_code_location.hpp>
#include <nostd/string_view.hpp>
#include <nostd/type_info.hpp>
#include <nostd/types.hpp>

#include <stddef.h>

#include "check.hpp"

using namespace nostd;

const Type_Info *get_s32_type_info_from_other_tu() noexcept;

namespace sample {

struct Widget {
    s32 value;

    s32 method(s32) const { return value; }

    static s32 id() { return 7; }
};

template <typename T>
struct Box {
    T item;
};

enum class Color : u8 {
    RED,
};

union Number {
    s32 integer;
    f32 floating;
};

struct Forward;
extern Forward forward;

constexpr const Type_Info *incomplete_info = get_type_info<Forward>();
static_assert(incomplete_info->size == 0 && incomplete_info->alignment == 0);
static_assert(get_type_info(forward)->size == 0);

struct alignas(32) Forward {
    u8 bytes[32];
};

constexpr const Type_Info *complete_info = get_type_info<Forward>();
static_assert(complete_info->size == sizeof(Forward) && complete_info->alignment == alignof(Forward));
static_assert(get_type_info(forward)->size == sizeof(Forward));

void work(s32) {}

} // namespace sample

constexpr s32               number        = 1;
constexpr const s32         const_number  = 1;
constexpr Type_Index        int_index     = Type_Index{number};
constexpr Type_Index        const_index   = Type_Index{const_number};
constexpr const Type_Info  *int_info      = get_type_info(number);
constexpr const Type_Info  *created_info  = get_type_info<s32>();
constexpr Type_Index        created_index = create_type_index<s32>();
constexpr Type_Index        float_index   = create_type_index<f32>();
constexpr const Type_Info  *float_info    = get_type_info<f32>();
constexpr u64               int_name_hash = fnv1a_hash(get_qualified_type_name<s32>());
constexpr usize             int_type_hash = sizeof(usize) < sizeof(u64) ? fold_hash(int_name_hash) : static_cast<usize>(int_name_hash);

static_assert(offsetof(Type_Info, type) == 0);
static_assert(offsetof(Integer_Type_Info, info) == 0);
static_assert(int_info->size == sizeof(s32) && int_info->alignment == alignof(s32));
static_assert(get_type_info<s32[3]>()->size == sizeof(s32[3]));
static_assert(get_type_info<s32[]>()->size == 0 && get_type_info<s32[]>()->alignment == 0);

constexpr const Type_Info *void_info      = get_type_info<void>();
constexpr const Type_Info *reference_info = get_type_info<s32 &>();
constexpr const Type_Info *function_info  = get_type_info<decltype(sample::work)>();
static_assert(void_info->size == 0 && void_info->alignment == 0);
static_assert(reference_info->size == 0 && reference_info->alignment == 0);
static_assert(function_info->size == 0 && function_info->alignment == 0);

constexpr const Type_Info *cv_info = get_type_info<const volatile s32>();

template <typename Address>
concept Can_Cast_To_Mutable = requires(Address address) {
    try_cast<s32>(address, int_info);
};

static_assert(Can_Cast_To_Mutable<void *>);
static_assert(!Can_Cast_To_Mutable<const void *>);
static_assert(!Can_Cast_To_Mutable<volatile void *>);

constexpr bool type_metadata_works() noexcept {
    if (int_info->type != Type_Info_Tag::INTEGER) return false;
    if (float_info->type != Type_Info_Tag::FLOAT) return false;
    if (get_type_info<long double>()->type != Type_Info_Tag::FLOAT) return false;
    if (get_type_info<bool>()->type != Type_Info_Tag::BOOL) return false;
    if (get_type_info<char>()->type != Type_Info_Tag::CHARACTER) return false;
    if (get_type_info<sample::Color>()->type != Type_Info_Tag::ENUM) return false;
    if (get_type_info<sample::Widget>()->type != Type_Info_Tag::STRUCT) return false;
    if (get_type_info<sample::Number>()->type != Type_Info_Tag::UNION) return false;
    if (sample::incomplete_info->type != Type_Info_Tag::STRUCT || !is_castable(sample::incomplete_info)) return false;
    if (sample::complete_info == sample::incomplete_info) return false;
    if (create_type_index(sample::complete_info) != create_type_index(sample::incomplete_info)) return false;
    if (sample::complete_info->type_token != sample::incomplete_info->type_token) return false;
    if (get_type_info<decltype(&sample::work)>()->type != Type_Info_Tag::POINTER) return false;
    if (get_type_info<decltype(&sample::Widget::method)>()->type != Type_Info_Tag::MEMBER_POINTER) return false;
    if (get_type_info<decltype(nullptr)>()->type != Type_Info_Tag::NULL_POINTER) return false;
    if (get_type_info<s32[3]>()->type != Type_Info_Tag::ARRAY) return false;
    if (get_type_info<s32[]>()->type != Type_Info_Tag::ARRAY || !is_castable(get_type_info<s32[]>())) return false;
    if (void_info->type != Type_Info_Tag::VOID || is_castable(void_info)) return false;
    if (reference_info->type != Type_Info_Tag::REFERENCE || is_castable(reference_info)) return false;
    if (function_info->type != Type_Info_Tag::FUNCTION || is_castable(function_info)) return false;
    if (get_type_info<void() const &>()->type != Type_Info_Tag::FUNCTION) return false;

    if (!cv_info->is_const || !cv_info->is_volatile || !is_castable(cv_info)) return false;
    if (get_type_info(const_number)->is_const) return false;
    if (get_type_info(const_number)->type_token != created_info->type_token) return false;
    if (create_type_index(cv_info) != create_type_index<const volatile s32>()) return false;
    if (cv_info->type_token == created_info->type_token) return false;
    if (get_type_info<const s32 *>()->is_const) return false;
    if (!get_type_info<s32 *const>()->is_const) return false;
    return true;
}

constexpr auto plain_lambda   = [](s32) {};
constexpr auto generic_lambda = [](auto) {};

// GCC names a closure from its function and signature, with no source location.
// Different functions keep those two closures distinct on every supported compiler.
constexpr auto left_lambda() { return [](s32) {}; }
constexpr auto right_lambda() { return [](s32) {}; }

constexpr bool type_info_works() noexcept {
    if (get_qualified_type_name<s32>() != "int") return false;
    if (get_type_name<s32>() != "int") return false;
    if (get_qualified_type_name<const s32>() != "const int") return false;
    if (get_qualified_type_name<void>() != "void") return false;
    if (!contains(get_qualified_type_name<s32 &>(), "&")) return false;
    if (!contains(get_qualified_type_name<s32 *>(), "*")) return false;
    if (!contains(get_qualified_type_name<s32[4]>(), "[4]")) return false;
    if (get_qualified_type_name<s32>().data != get_qualified_type_name<s32>().data) return false;
    if (get_qualified_type_name<s32>().data[get_qualified_type_name<s32>().size] != '\0') return false;

    if (get_type_name<sample::Widget>() != "Widget") return false;
    if (get_qualified_type_name<sample::Widget>() != "sample::Widget") return false;
    if (get_type_name<sample::Box<s32>>() != "Box<int>") return false;
    if (get_qualified_type_name<sample::Box<s32>>() != "sample::Box<int>") return false;
    if (get_type_name<sample::Box<sample::Widget>>() != "Box<sample::Widget>") return false;
    if (get_qualified_type_name<sample::Color>() != "sample::Color") return false;
    if (get_type_name<Type_Index>() != "Type_Index") return false;
    if (get_qualified_type_name<Type_Index>() != "nostd::Type_Index") return false;

    if (get_function_name<&sample::work>() != "work") return false;
    if (get_qualified_function_name<&sample::work>() != "sample::work") return false;
    if (get_function_name<&sample::Widget::method>() != "method") return false;
    if (get_qualified_function_name<&sample::Widget::method>() != "sample::Widget::method") return false;
    if (get_function_name<&sample::Widget::id>() != "id") return false;
    if (get_qualified_function_name<&sample::Widget::id>() != "sample::Widget::id") return false;
    if (get_qualified_function_name<&sample::work>().data[get_qualified_function_name<&sample::work>().size] != '\0') {
        return false;
    }

    if (int_index != const_index) return false;
    if (int_index != created_index) return false;
    if (create_type_index<const s32>() == int_index) return false;
    if (int_info != created_info) return false;
    if (int_index != create_type_index(int_info)) return false;
    if (int_info->name != "int") return false;
    if (get_type_name(int_info) != "int") return false;
    if (get_qualified_type_name(int_info) != "int") return false;
    if (get_type_name(number) != "int") return false;
    if (get_qualified_type_name(const_number) != "int") return false;
    if (get_type_info(const_number) != int_info) return false;

    if (!(Type_Index{} == Type_Index{})) return false;
    if (!is_empty(Type_Index{})) return false;
    const Type_Info *empty_info = nullptr;
    if (!is_empty(empty_info) || is_castable(empty_info)) return false;
    if (!is_empty(create_type_index(empty_info))) return false;
    if (!is_empty(get_type_name(empty_info))) return false;
    if (is_empty(int_index)) return false;
    if (is_empty(int_info)) return false;
    if (int_index == Type_Index{}) return false;
    if (Type_Index{s32{}} == Type_Index{f32{}}) return false;
    if (create_type_index(float_info) != float_index) return false;
    if (create_type_index<s32 *>() == create_type_index<s32>()) return false;
    if (create_type_index<const s32 *>() == create_type_index<s32 *>()) return false;

    if (compare(int_index, int_index) != 0) return false;
    if ((compare(int_index, create_type_index<f32>()) < 0) != (int_index.hash < create_type_index<f32>().hash)) {
        return false;
    }

    if ((int_index < float_index) != (compare(int_index, float_index) < 0)) return false;
    if ((int_index > float_index) != (compare(int_index, float_index) > 0)) return false;
    if (int_index < int_index) return false;
    if (int_index > int_index) return false;

    if (int_index.hash != int_type_hash) return false;
    if (hash(int_index) != static_cast<u64>(int_index.hash)) return false;
    if (!Is_Hashable<Type_Index>) return false;

    if (!Is_Lambda<decltype(plain_lambda)>) return false;
    if (!Is_Lambda<const decltype(plain_lambda)>) return false;
    if (!Is_Lambda<decltype(generic_lambda)>) return false;
    if (Is_Functor<decltype(plain_lambda)>) return false;
    if (!Is_Functor<sample::Widget>) return false;
    if (Is_Lambda<sample::Widget>) return false;
    if (Is_Lambda<s32>) return false;
    if (Is_Functor<s32>) return false;
    if (create_type_index<decltype(left_lambda())>() == create_type_index<decltype(right_lambda())>()) return false;
    return true;
}

namespace {

bool g_reflection_assert_called = false;
String_View g_reflection_panic_message;

bool on_reflection_assert(const char *, usize, const char *, usize, const Source_Code_Location &) noexcept {
    g_reflection_assert_called = true;
    return false;
}

bool on_reflection_panic(const char *message, usize size, const Source_Code_Location &) noexcept {
    g_reflection_panic_message = create_string_view(message, size);
    return false;
}

void test_reflection_casts() {
    const Integer_Type_Info *signed_info   = try_get_integer_type_info(int_info);
    const Integer_Type_Info *unsigned_info = try_get_integer_type_info(get_type_info<u32>());
    CHECK(signed_info != nullptr && signed_info->is_signed && &signed_info->info == int_info);
    CHECK(unsigned_info != nullptr && !unsigned_info->is_signed);
    CHECK(try_get_integer_type_info(float_info) == nullptr);
    CHECK(try_get_integer_type_info(nullptr) == nullptr);

    sample::Forward forward{};
    CHECK(try_cast<sample::Forward>(&forward, sample::incomplete_info) == &forward);
    CHECK(try_cast<sample::Forward>(&forward, sample::complete_info) == &forward);

    s32 value     = 42;
    void *address = &value;
    CHECK(get_s32_type_info_from_other_tu() == int_info);
    CHECK(try_cast<s32>(address, int_info) == &value);
    CHECK(cast<s32>(address, get_s32_type_info_from_other_tu()) == &value);
    CHECK(try_cast<f32>(address, int_info) == nullptr);
    CHECK(try_cast<s32>(address, nullptr) == nullptr);
    CHECK(try_cast<s32>(address, void_info) == nullptr);
    CHECK(try_cast<s32>(nullptr, int_info) == nullptr);

    Type_Info colliding_info = *float_info;
    colliding_info.name      = int_info->name;
    colliding_info.index     = int_info->index;
    CHECK(colliding_info.index == int_info->index);
    CHECK(try_cast<s32>(address, &colliding_info) == nullptr);

    const void *const_address = &const_number;
    CHECK(try_cast<const s32>(const_address, get_type_info<const s32>()) == &const_number);
    CHECK(try_cast<const s32>(const_address, int_info) == nullptr);

    volatile s32 volatile_value     = 7;
    volatile void *volatile_address = &volatile_value;
    CHECK(try_cast<volatile s32>(volatile_address, get_type_info<volatile s32>()) == &volatile_value);
    const volatile s32 cv_value     = 8;
    const volatile void *cv_address = &cv_value;
    CHECK(try_cast<const volatile s32>(cv_address, cv_info) == &cv_value);

    s32 values[3]       = {1, 2, 3};
    void *array_address = &values;
    CHECK(try_cast<s32[3]>(array_address, get_type_info<s32[3]>()) == &values);
    CHECK(try_cast<s32[2]>(array_address, get_type_info<s32[3]>()) == nullptr);

    auto function_pointer  = &sample::work;
    void *function_address = &function_pointer;
    using Function_Pointer = decltype(function_pointer);
    CHECK(try_cast<Function_Pointer>(function_address, get_type_info<Function_Pointer>()) == &function_pointer);

    Assertion_Handler previous_assert = get_assertion_handler();
    Panic_Handler previous_panic      = get_panic_handler();
    set_assertion_handler(on_reflection_assert);
    set_panic_handler(on_reflection_panic);
    CHECK(cast<s32>(address, float_info) == nullptr);
    CHECK(g_reflection_panic_message == "Reflection cast failed!");
    CHECK(g_reflection_assert_called == (NOSTD_ASSERTIONS_ENABLED != 0));
    g_reflection_panic_message = {};
    CHECK(cast<s32>(address, nullptr) == nullptr);
    CHECK(g_reflection_panic_message == "Reflection cast failed!");
    set_assertion_handler(previous_assert);
    set_panic_handler(previous_panic);
}

} // namespace

void test_type_info() {
    struct Local {
        s32 value;
    };
    constexpr auto local_type_works = []() constexpr {
        if (get_type_name<Local>() != "Local") return false;
        if (!Is_Functor<Local>) return false;
        if (Is_Lambda<Local>) return false;
        return true;
    };

    CHECK(type_info_works());
    CHECK(type_metadata_works());
    CHECK(local_type_works());
    test_reflection_casts();

    const s32 *pointer       = &number;
    s32 mutable_number       = 0;
    s32 *const const_pointer = &mutable_number;
    CHECK(create_type_index(pointer) == create_type_index<const s32 *>());
    CHECK(create_type_index(const_pointer) == create_type_index<s32 *>());

    auto runtime_lambda = [] { return 1; };
    CHECK(Is_Lambda<decltype(runtime_lambda)>);
}
