#pragma once

#include <nostd/types.hpp>

namespace nostd {

namespace detail {

template <typename A, typename B>
struct Same {
    static constexpr bool value = false;
};

template <typename A>
struct Same<A, A> {
    static constexpr bool value = true;
};

template <typename T>
struct Pointer {
    static constexpr bool value = false;
};

template <typename T>
struct Pointer<T *> {
    static constexpr bool value = true;
};

template <typename T>
struct Pointer<T *const> {
    static constexpr bool value = true;
};

template <typename T>
struct Pointer<T *volatile> {
    static constexpr bool value = true;
};

template <typename T>
struct Pointer<T *const volatile> {
    static constexpr bool value = true;
};

template <typename T>
struct Reference {
    static constexpr bool value = false;
};

template <typename T>
struct Reference<T &> {
    static constexpr bool value = true;
};

template <typename T>
struct Reference<T &&> {
    static constexpr bool value = true;
};

template <typename T>
struct Array {
    static constexpr bool value = false;
};

template <typename T, usize N>
struct Array<T[N]> {
    static constexpr bool value = true;
};

} // namespace detail

template <typename T>
struct Type_Identity {
    using Type = T;
};

template <typename T>
using Identity = typename Type_Identity<T>::Type;

template <typename T>
struct Remove_Const {
    using Type = T;
};

template <typename T>
struct Remove_Const<const T> {
    using Type = T;
};

template <typename T>
using Remove_Const_Type = typename Remove_Const<T>::Type;

template <typename T>
struct Remove_Volatile {
    using Type = T;
};

template <typename T>
struct Remove_Volatile<volatile T> {
    using Type = T;
};

template <typename T>
using Remove_Volatile_Type = typename Remove_Volatile<T>::Type;

template <typename T>
struct Remove_CV {
    using Type = Remove_Volatile_Type<Remove_Const_Type<T>>;
};

template <typename T>
using Remove_CV_Type = typename Remove_CV<T>::Type;

template <typename T>
struct Remove_Pointer {
    using Type = T;
};

template <typename T>
struct Remove_Pointer<T *> {
    using Type = T;
};

template <typename T>
struct Remove_Pointer<T *const> {
    using Type = T;
};

template <typename T>
struct Remove_Pointer<T *volatile> {
    using Type = T;
};

template <typename T>
struct Remove_Pointer<T *const volatile> {
    using Type = T;
};

template <typename T>
using Remove_Pointer_Type = typename Remove_Pointer<T>::Type;

template <typename T>
struct Remove_Reference {
    using Type = T;
};

template <typename T>
struct Remove_Reference<T &> {
    using Type = T;
};

template <typename T>
struct Remove_Reference<T &&> {
    using Type = T;
};

template <typename T>
using Remove_Reference_Type = typename Remove_Reference<T>::Type;

// Reference first, then cv. `const int &` is a reference to const int.
template <typename T>
using Remove_CVRef_Type = Remove_CV_Type<Remove_Reference_Type<T>>;

template <typename A, typename B>
concept Is_Same = detail::Same<A, B>::value;

template <typename T>
concept Is_Const = Is_Same<T, const Remove_Const_Type<T>>;

template <typename T>
concept Is_Reference = detail::Reference<T>::value;

template <typename T>
concept Is_Pointer = detail::Pointer<T>::value;

template <typename T>
concept Is_Array = detail::Array<T>::value;

template <typename T>
concept Is_Enum = __is_enum(Remove_CVRef_Type<T>);

// A struct or a class. C++ does not distinguish them. A union is Is_Union.
template <typename T>
concept Is_Struct = __is_class(Remove_CVRef_Type<T>);

template <typename T>
concept Is_Union = __is_union(Remove_CVRef_Type<T>);

template <typename T>
concept Is_Bool = Is_Same<Remove_CVRef_Type<T>, bool>;

template <typename T>
concept Is_Character =
        Is_Same<Remove_CVRef_Type<T>, char> ||
        Is_Same<Remove_CVRef_Type<T>, char8> ||
        Is_Same<Remove_CVRef_Type<T>, char16> ||
        Is_Same<Remove_CVRef_Type<T>, char32> ||
        Is_Same<Remove_CVRef_Type<T>, wchar>;

template <typename T>
concept Is_Floating =
        Is_Same<Remove_CVRef_Type<T>, f32> ||
        Is_Same<Remove_CVRef_Type<T>, f64>;

// `long` is a different type from `s32` and `s64`. bool, character types, and
// enumerations stay on their own concepts.
template <typename T>
concept Is_Signed_Integer =
        Is_Same<Remove_CVRef_Type<T>, s8> ||
        Is_Same<Remove_CVRef_Type<T>, s16> ||
        Is_Same<Remove_CVRef_Type<T>, s32> ||
        Is_Same<Remove_CVRef_Type<T>, long> ||
        Is_Same<Remove_CVRef_Type<T>, s64>;

template <typename T>
concept Is_Unsigned_Integer =
        Is_Same<Remove_CVRef_Type<T>, u8> ||
        Is_Same<Remove_CVRef_Type<T>, u16> ||
        Is_Same<Remove_CVRef_Type<T>, u32> ||
        Is_Same<Remove_CVRef_Type<T>, unsigned long> ||
        Is_Same<Remove_CVRef_Type<T>, u64>;

template <typename T>
concept Is_Integer = Is_Signed_Integer<T> || Is_Unsigned_Integer<T>;

// Top-level const and volatile do not change the property. A reference is not
// an object that can be copied, and a pointer is copyable on its own.
template <typename T>
concept Is_Trivially_Copyable = __is_trivially_copyable(Remove_CV_Type<T>);

// `__is_constructible(T)` is the default constructor. References are not.
template <typename T>
concept Is_Default_Constructible = __is_constructible(T);

// Owning storage. Const and references are not values that can be filled.
template <typename T>
concept Is_Trivial_Value =
        Is_Trivially_Copyable<T> &&
        Is_Default_Constructible<T> &&
        !Is_Const<T> &&
        !Is_Reference<T>;

namespace detail {

template <typename Left, typename Right>
concept Equal_Comparable = requires(const Left &left, const Right &right) {
    left == right;
};

template <typename Left, typename Right>
concept Not_Equal_Comparable = requires(const Left &left, const Right &right) {
    left != right;
};

template <typename Left, typename Right>
concept Less_Comparable = requires(const Left &left, const Right &right) {
    left < right;
};

template <typename Left, typename Right>
concept Greater_Comparable = requires(const Left &left, const Right &right) {
    left > right;
};

template <typename Left, typename Right>
concept Less_Equal_Comparable = requires(const Left &left, const Right &right) {
    left <= right;
};

template <typename Left, typename Right>
concept Greater_Equal_Comparable = requires(const Left &left, const Right &right) {
    left >= right;
};

} // namespace detail

// One argument means the type compares with itself. References and cv do not change the answer.
template <typename Left, typename Right = Left>
concept Is_Equal_Comparable =
        detail::Equal_Comparable<Remove_CVRef_Type<Left>, Remove_CVRef_Type<Right>>;

template <typename Left, typename Right = Left>
concept Is_Not_Equal_Comparable =
        detail::Not_Equal_Comparable<Remove_CVRef_Type<Left>, Remove_CVRef_Type<Right>>;

template <typename Left, typename Right = Left>
concept Is_Less_Comparable =
        detail::Less_Comparable<Remove_CVRef_Type<Left>, Remove_CVRef_Type<Right>>;

template <typename Left, typename Right = Left>
concept Is_Greater_Comparable =
        detail::Greater_Comparable<Remove_CVRef_Type<Left>, Remove_CVRef_Type<Right>>;

template <typename Left, typename Right = Left>
concept Is_Less_Equal_Comparable =
        detail::Less_Equal_Comparable<Remove_CVRef_Type<Left>, Remove_CVRef_Type<Right>>;

template <typename Left, typename Right = Left>
concept Is_Greater_Equal_Comparable =
        detail::Greater_Equal_Comparable<Remove_CVRef_Type<Left>, Remove_CVRef_Type<Right>>;

template <usize... Indices>
struct Index_Sequence {};

template <usize Count, usize... Indices>
struct Index_Sequence_Builder : Index_Sequence_Builder<Count - 1, Count - 1, Indices...> {};

template <usize... Indices>
struct Index_Sequence_Builder<0, Indices...> {
    using Type = Index_Sequence<Indices...>;
};

template <usize Count>
using Make_Index_Sequence = typename Index_Sequence_Builder<Count>::Type;

// A value, not a branch. Branches use `if consteval`.
// `if constexpr (is_comptime_evaluated())` is always true.
[[nodiscard]] constexpr bool is_comptime_evaluated() noexcept {
    return __builtin_is_constant_evaluated();
}

} // namespace nostd
