#pragma once

#include <nostd/hash.hpp>
#include <nostd/meta.hpp>
#include <nostd/string_view.hpp>
#include <nostd/types.hpp>

namespace nostd {

// C++23 has no reflection. Names are read from the compiler's function
// signature and copied into static storage: the matching slice of that
// signature is not a C string, and the view has to outlive the call.
namespace detail {

template <usize N>
struct Fixed_String {
    char data[N + 1] = {};

    explicit consteval Fixed_String(String_View text) noexcept {
        for (usize index = 0; index < N; index += 1) {
            data[index] = text.data[index];
        }
        data[N] = '\0';
    }
};

template <usize N>
[[nodiscard]] constexpr String_View fixed_string_view(const Fixed_String<N> &text) noexcept {
    return create_string_view(text.data, N);
}

template <usize Capacity>
struct Name_Scratch {
    char data[Capacity + 1] = {};
    usize size              = 0;
};

template <usize Capacity>
consteval void push_char(Name_Scratch<Capacity> *text, char unit) noexcept {
    text->data[text->size] = unit;
    text->size             += 1;
}

template <usize Capacity>
[[nodiscard]] consteval String_View get_scratch_text(const Name_Scratch<Capacity> &text) noexcept {
    return create_string_view(text.data, text.size);
}

[[nodiscard]] consteval String_View get_signature_argument(
        String_View function,
        String_View prefix,
        String_View suffix) noexcept {
    const Find_Index prefix_at = find_index(function, prefix);
    const Find_Index suffix_at = find_index_from_right(function, suffix);
    if (!prefix_at.found || !suffix_at.found) return {};

    const usize start = prefix_at.index + prefix.size;
    if (start > suffix_at.index) return {};
    return slice(function, start, suffix_at.index - start);
}

// GCC prints `T = Alias; Alias = canonical` for some aliases. The name we
// asked for is the text before the first semicolon.
[[nodiscard]] constexpr String_View strip_compiler_alias(String_View name) noexcept {
#if defined(__GNUC__) && !defined(__clang__)
    const Find_Index semicolon = find_index(name, ';');
    if (semicolon.found) return slice(name, 0, semicolon.index);
#endif
    return name;
}

[[nodiscard]] constexpr bool is_identifier_char(char unit) noexcept {
    const bool letter = (unit >= 'A' && unit <= 'Z') || (unit >= 'a' && unit <= 'z');
    const bool digit  = unit >= '0' && unit <= '9';
    return letter || digit || unit == '_';
}

// MSVC writes `struct nostd::Widget` and `class main::<lambda_1>`. Those
// keywords are not part of the type. Clang and GCC do not emit them.
[[nodiscard]] constexpr usize skip_msvc_type_keyword(String_View raw, usize index) noexcept {
#if !defined(_MSC_VER) || defined(__clang__)
    (void)raw;
    return index;
#else
    const bool boundary = index == 0 || !is_identifier_char(raw.data[index - 1]);
    if (!boundary) return index;

    constexpr String_View keywords[] = {"class ", "struct ", "enum ", "union "};
    for (usize keyword_index = 0; keyword_index < 4; keyword_index += 1) {
        const String_View keyword = keywords[keyword_index];
        if (index + keyword.size > raw.size) continue;

        bool matches = true;
        for (usize offset = 0; offset < keyword.size; offset += 1) {
            if (raw.data[index + offset] != keyword.data[offset]) {
                matches = false;
                break;
            }
        }
        if (matches) return index + keyword.size;
    }
    return index;
#endif
}

template <usize Capacity>
[[nodiscard]] consteval auto clean_type_name(String_View raw) noexcept -> Name_Scratch<Capacity> {
    Name_Scratch<Capacity> cleaned{};
    bool quoted = false;
    usize index = 0;

    while (index < raw.size) {
        const char unit = raw.data[index];
        if (quoted) {
            push_char(&cleaned, unit);
            index += 1;
            if (unit == '\\' && index < raw.size) {
                push_char(&cleaned, raw.data[index]);
                index += 1;
            } else if (unit == '"') {
                quoted = false;
            }
            continue;
        }

        if (unit == '"') {
            quoted = true;
            push_char(&cleaned, unit);
            index += 1;
            continue;
        }

        const usize skipped = skip_msvc_type_keyword(raw, index);
        if (skipped != index) {
            index = skipped;
            continue;
        }

        push_char(&cleaned, unit);
        index += 1;
    }
    return cleaned;
}

// Last `::` outside template arguments, function parameters, and string
// non-type arguments.
[[nodiscard]] constexpr String_View get_unqualified_name(String_View full_name) noexcept {
    usize depth          = 0;
    usize last_separator = 0;
    bool quoted          = false;

    for (usize index = 0; index < full_name.size; index += 1) {
        const char unit = full_name.data[index];
        if (quoted) {
            if (unit == '\\' && index + 1 < full_name.size) {
                index += 1;
                continue;
            }
            if (unit == '"') quoted = false;
            continue;
        }
        if (unit == '"') {
            quoted = true;
            continue;
        }
        if (unit == '<' || unit == '(') {
            depth += 1;
            continue;
        }
        if ((unit == '>' || unit == ')') && depth > 0) {
            depth -= 1;
            continue;
        }
        if (depth == 0 && unit == ':' && index + 1 < full_name.size && full_name.data[index + 1] == ':') {
            last_separator = index + 2;
            index += 1;
        }
    }

    return slice(full_name, last_separator);
}

// Drops the return type, the leading address-of marker, and an MSVC calling
// convention. A convention match returns immediately so `operator new` keeps
// its space.
[[nodiscard]] constexpr String_View strip_function_decorations(String_View name) noexcept {
    if (!is_empty(name) && name.data[0] == '&') name = slice(name, 1);

    const Find_Index open = find_index(name, '(');
    String_View before    = name;
    if (open.found) before = slice(name, 0, open.index);

#if defined(_MSC_VER) && !defined(__clang__)
    constexpr String_View conventions[] = {
            " __cdecl ",
            " __stdcall ",
            " __fastcall ",
            " __thiscall ",
            " __vectorcall ",
            " __clrcall ",
    };
    usize convention_at  = USIZE_MAX;
    usize convention_end = 0;
    for (usize convention_index = 0; convention_index < 6; convention_index += 1) {
        const String_View convention = conventions[convention_index];
        const Find_Index at          = find_index_from_right(before, convention);
        if (!at.found) continue;
        if (convention_at == USIZE_MAX || at.index >= convention_at) {
            convention_at  = at.index;
            convention_end = at.index + convention.size;
        }
    }
    if (convention_at != USIZE_MAX) return slice(before, convention_end);
#endif

    const Find_Index space = find_index_from_right(before, ' ');
    if (space.found) return slice(before, space.index + 1);
    return before;
}

template <typename T>
[[nodiscard]] consteval String_View extract_type_name() noexcept {
#ifdef __clang__
    constexpr String_View function = __PRETTY_FUNCTION__;
    constexpr String_View prefix   = "[T = ";
    constexpr String_View suffix   = "]";
#elif defined(__GNUC__)
    constexpr String_View function = __PRETTY_FUNCTION__;
    constexpr String_View prefix   = "with T = ";
    constexpr String_View suffix   = "]";
#elif defined(_MSC_VER)
    constexpr String_View function = __FUNCSIG__;
    constexpr String_View prefix   = "extract_type_name<";
    constexpr String_View suffix   = ">(void)";
#else
#error "nostd::Type_Info: unsupported compiler"
#endif
    return strip_compiler_alias(get_signature_argument(function, prefix, suffix));
}

template <auto Fn>
[[nodiscard]] consteval String_View extract_function_name() noexcept {
#ifdef __clang__
    constexpr String_View function = __PRETTY_FUNCTION__;
    constexpr String_View prefix   = "[Fn = ";
    constexpr String_View suffix   = "]";
#elif defined(__GNUC__)
    constexpr String_View function = __PRETTY_FUNCTION__;
    constexpr String_View prefix   = "with auto Fn = ";
    constexpr String_View suffix   = "]";
#elif defined(_MSC_VER)
    constexpr String_View function = __FUNCSIG__;
    constexpr String_View prefix   = "extract_function_name<";
    constexpr String_View suffix   = ">(void)";
#else
#error "nostd::Type_Info: unsupported compiler"
#endif
    return strip_function_decorations(strip_compiler_alias(get_signature_argument(function, prefix, suffix)));
}

template <typename T>
[[nodiscard]] consteval auto make_type_name_storage() noexcept {
    constexpr String_View extracted = extract_type_name<T>();
    constexpr auto cleaned          = clean_type_name<extracted.size>(extracted);
    static_assert(cleaned.size > 0, "nostd could not read this type's name from the compiler!");
    return Fixed_String<cleaned.size>(get_scratch_text(cleaned));
}

template <auto Fn>
[[nodiscard]] consteval auto make_function_name_storage() noexcept {
    constexpr String_View extracted = extract_function_name<Fn>();
    constexpr auto cleaned          = clean_type_name<extracted.size>(extracted);
    static_assert(cleaned.size > 0, "nostd could not read this function's name from the compiler!");
    return Fixed_String<cleaned.size>(get_scratch_text(cleaned));
}

template <typename T>
inline constexpr auto TYPE_NAME_STORAGE = make_type_name_storage<T>();

template <auto Fn>
inline constexpr auto FUNCTION_NAME_STORAGE = make_function_name_storage<Fn>();

template <typename T>
[[nodiscard]] constexpr String_View get_qualified_type_name() noexcept {
    return fixed_string_view(TYPE_NAME_STORAGE<T>);
}

template <auto Fn>
[[nodiscard]] constexpr String_View qualified_function_name() noexcept {
    return fixed_string_view(FUNCTION_NAME_STORAGE<Fn>);
}

// FNV-1a of the qualified name. A usize narrower than u64 stores fold_hash.
// GCC names a lambda by its function and signature, so two closures with
// that same signature in one function share a hash.
template <typename T>
[[nodiscard]] constexpr usize compute_type_hash() noexcept {
    const u64 full = fnv1a_hash(get_qualified_type_name<T>());
    if constexpr (sizeof(usize) < sizeof(u64)) {
        return fold_hash(full);
    } else {
        return static_cast<usize>(full);
    }
}

template <typename T>
[[nodiscard]] constexpr bool is_lambda_type() noexcept {
    constexpr String_View name = get_qualified_type_name<T>();
#ifdef __clang__
    // clang-cl defines _MSC_VER too. Its signature still says `(lambda at ...)`.
    return contains(name, "(lambda at");
#elif defined(_MSC_VER)
    return contains(name, "<lambda_");
#elif defined(__GNUC__)
    return contains(name, "<lambda(") || contains(name, "<lambda>");
#else
    return false;
#endif
}

} // namespace detail

enum class Type_Info_Tag : u8 {
    NONE,
    VOID,
    BOOL,
    CHARACTER,
    INTEGER,
    FLOAT,
    ENUM,
    STRUCT,
    UNION,
    POINTER,
    MEMBER_POINTER,
    ARRAY,
    REFERENCE,
    FUNCTION,
    NULL_POINTER,
    OTHER,
};

namespace detail {

template <typename T>
concept Is_Type_Info_Function = !Is_Reference<T> && Is_Same<Remove_CV_Type<T>, const Remove_CV_Type<T>>;

template <typename T>
concept Is_Type_Info_Object =
        !Is_Reference<T> && !Is_Type_Info_Function<T> && !Is_Same<Remove_CV_Type<T>, void>;

template <typename T>
inline constexpr bool IS_UNBOUNDED_ARRAY = false;

template <typename T>
inline constexpr bool IS_UNBOUNDED_ARRAY<T[]> = true;

template <typename T>
inline constexpr bool IS_MEMBER_POINTER = false;

template <typename Member, typename Owner>
inline constexpr bool IS_MEMBER_POINTER<Member Owner::*> = true;

template <typename T>
[[nodiscard]] consteval Type_Info_Tag get_type_info_tag() noexcept {
    using Type = Remove_CV_Type<T>;
    if constexpr (Is_Reference<Type>)                              return Type_Info_Tag::REFERENCE;
    if constexpr (Is_Type_Info_Function<Type>)                     return Type_Info_Tag::FUNCTION;
    if constexpr (Is_Same<Type, void>)                             return Type_Info_Tag::VOID;
    if constexpr (Is_Bool<Type>)                                   return Type_Info_Tag::BOOL;
    if constexpr (Is_Character<Type>)                              return Type_Info_Tag::CHARACTER;
    if constexpr (Is_Integer<Type>)                                return Type_Info_Tag::INTEGER;
    if constexpr (Is_Floating<Type> || Is_Same<Type, long double>) return Type_Info_Tag::FLOAT;
    if constexpr (Is_Enum<Type>)                                   return Type_Info_Tag::ENUM;
    if constexpr (Is_Struct<Type>)                                 return Type_Info_Tag::STRUCT;
    if constexpr (Is_Union<Type>)                                  return Type_Info_Tag::UNION;
    if constexpr (Is_Pointer<Type>)                                return Type_Info_Tag::POINTER;
    if constexpr (IS_MEMBER_POINTER<Type>)                         return Type_Info_Tag::MEMBER_POINTER;
    if constexpr (Is_Array<Type> || IS_UNBOUNDED_ARRAY<Type>)      return Type_Info_Tag::ARRAY;
    if constexpr (Is_Same<Type, decltype(nullptr)>)                return Type_Info_Tag::NULL_POINTER;
    return Type_Info_Tag::OTHER;
}

struct Type_Layout {
    usize size      = 0;
    usize alignment = 0;
};

// Keep completeness in the template arguments so both layouts can coexist.
template <typename T, bool Has_Layout = Is_Type_Info_Object<T> && requires { sizeof(T); alignof(T); }>
[[nodiscard]] consteval Type_Layout get_type_layout() noexcept {
    if constexpr (Has_Layout) return {.size = sizeof(T), .alignment = alignof(T)};
    return {};
}

// Writable so identical read-only data folding cannot merge type identities.
template <Is_Type_Info_Object T>
inline constinit u8 TYPE_TOKEN = 0;

} // namespace detail

struct Type_Info;

// Hash 0 is empty. A real name does not hash to 0 with FNV-1a.
struct Type_Index {
    usize hash = 0;

    constexpr Type_Index() noexcept = default;

    // Top-level const and volatile are dropped, so a const object and a
    // mutable object of the same type share an index. `create_type_index<T>()`
    // keeps them.
    template <typename T>
        requires (!Is_Same<Remove_CV_Type<T>, Type_Index> && !Is_Same<Remove_CV_Type<T>, Type_Info>)
    constexpr Type_Index(const T &/*value*/) noexcept
            : hash(detail::compute_type_hash<Remove_CV_Type<T>>()) {}
};

struct Type_Info {
    Type_Info_Tag type     = Type_Info_Tag::NONE;
    String_View name;
    Type_Index index;
    usize size             = 0;
    usize alignment        = 0;
    const void *type_token = nullptr;
    bool is_const          = false;
    bool is_volatile       = false;
};

struct Integer_Type_Info {
    Type_Info info;
    bool is_signed = false;
};

namespace detail {

template <typename T, Type_Layout Layout>
inline constexpr auto TYPE_INFO_STORAGE = []() consteval {
    Type_Info info{
        .type        = get_type_info_tag<T>(),
        .name        = get_qualified_type_name<T>(),
        .index       = {},
        .size        = Layout.size,
        .alignment   = Layout.alignment,
        .is_const    = !Is_Same<T, Remove_Const_Type<T>>,
        .is_volatile = !Is_Same<T, Remove_Volatile_Type<T>>,
    };
    info.index.hash = compute_type_hash<T>();
    if constexpr (Is_Type_Info_Object<T>) {
        info.type_token = &TYPE_TOKEN<T>;
    }
    if constexpr (get_type_info_tag<T>() == Type_Info_Tag::INTEGER) {
        return Integer_Type_Info{.info = info, .is_signed = Is_Signed_Integer<T>};
    } else {
        return info;
    }
}();

template <Is_Type_Info_Object T>
[[nodiscard]] constexpr bool is_exact_type(const Type_Info *info) noexcept {
    return info != nullptr && info->type_token == &TYPE_TOKEN<T>;
}

} // namespace detail

template <typename T>
[[nodiscard]] constexpr Type_Index create_type_index() noexcept {
    Type_Index index{};
    index.hash = detail::compute_type_hash<T>();
    return index;
}

template <typename T>
[[nodiscard]] constexpr Type_Index create_type_index(const T &value) noexcept {
    return value;
}

[[nodiscard]] constexpr Type_Index create_type_index(const Type_Info *info) noexcept {
    return info != nullptr ? info->index : Type_Index{};
}

template <typename T, detail::Type_Layout Layout = detail::get_type_layout<T>()>
[[nodiscard]] constexpr const Type_Info *get_type_info() noexcept {
    if constexpr (detail::get_type_info_tag<T>() == Type_Info_Tag::INTEGER) {
        return &detail::TYPE_INFO_STORAGE<T, Layout>.info;
    } else {
        return &detail::TYPE_INFO_STORAGE<T, Layout>;
    }
}

template <typename T, detail::Type_Layout Layout = detail::get_type_layout<Remove_CV_Type<T>>()>
[[nodiscard]] constexpr const Type_Info *get_type_info(const T &/*value*/) noexcept {
    return get_type_info<Remove_CV_Type<T>, Layout>();
}

template <typename T>
[[nodiscard]] constexpr String_View get_qualified_type_name() noexcept {
    return detail::get_qualified_type_name<T>();
}

[[nodiscard]] constexpr String_View get_qualified_type_name(const Type_Info *info) noexcept {
    return info != nullptr ? info->name : String_View{};
}

template <typename T>
[[nodiscard]] constexpr String_View get_qualified_type_name(const T &/*value*/) noexcept {
    return get_qualified_type_name<Remove_CV_Type<T>>();
}

template <typename T>
[[nodiscard]] constexpr String_View get_type_name() noexcept {
    return detail::get_unqualified_name(get_qualified_type_name<T>());
}

[[nodiscard]] constexpr String_View get_unqualified_name(const Type_Info *info) noexcept {
    return detail::get_unqualified_name(get_qualified_type_name(info));
}

[[nodiscard]] constexpr String_View get_type_name(const Type_Info *info) noexcept {
    return get_unqualified_name(info);
}

template <typename T>
[[nodiscard]] constexpr String_View get_type_name(const T &/*value*/) noexcept {
    return get_type_name<Remove_CV_Type<T>>();
}

template <auto Fn>
[[nodiscard]] constexpr String_View get_qualified_function_name() noexcept {
    return detail::qualified_function_name<Fn>();
}

template <auto Fn>
[[nodiscard]] constexpr String_View get_function_name() noexcept {
    return detail::get_unqualified_name(get_qualified_function_name<Fn>());
}

[[nodiscard]] constexpr bool operator==(Type_Index left, Type_Index right) noexcept {
    return left.hash == right.hash;
}

[[nodiscard]] constexpr bool operator!=(Type_Index left, Type_Index right) noexcept {
    return !(left == right);
}

[[nodiscard]] constexpr bool operator<(Type_Index left, Type_Index right) noexcept {
    return left.hash < right.hash;
}

[[nodiscard]] constexpr bool operator>(Type_Index left, Type_Index right) noexcept {
    return right.hash < left.hash;
}

[[nodiscard]] constexpr s32 compare(Type_Index left, Type_Index right) noexcept {
    if (left.hash < right.hash) return -1;
    if (right.hash < left.hash) return 1;
    return 0;
}

[[nodiscard]] constexpr bool is_empty(Type_Index index) noexcept {
    return index.hash == 0;
}

[[nodiscard]] constexpr bool is_empty(const Type_Info *info) noexcept {
    return info == nullptr;
}

[[nodiscard]] constexpr bool is_castable(const Type_Info *info) noexcept {
    return info != nullptr && info->type_token != nullptr;
}

[[nodiscard]] constexpr u64 hash(Type_Index index) noexcept {
    return static_cast<u64>(index.hash);
}

// A lambda closure. The check is the compiler's name for that closure.
template <typename T>
concept Is_Lambda = detail::is_lambda_type<Remove_CVRef_Type<T>>();

// A struct that is not a lambda closure. A union is not a functor.
template <typename T>
concept Is_Functor = Is_Struct<T> && !Is_Lambda<T>;

} // namespace nostd
