#pragma once

#include <nostd/assert.hpp>
#include <nostd/hash.hpp>
#include <nostd/panic.hpp>
#include <nostd/type_info.hpp>
#include <nostd/types.hpp>

namespace nostd {

namespace detail {

// A pointer to const or volatile does not convert to void *. Those qualifiers
// live in the type info.
template <typename T>
concept Any_Address_Converts = requires(T *value) {
    static_cast<void *>(value);
};

template <typename T>
[[nodiscard]] constexpr void *get_any_address(T *value) noexcept {
    if constexpr (Any_Address_Converts<T>) {
        return value;
    } else {
        return const_cast<void *>(static_cast<const volatile void *>(value));
    }
}

} // namespace detail

// Object types only. References, void, and functions are not objects Any can
// address. An array is an object; pass &array so the bound stays part of the type.
template <typename T>
concept Is_Any_Value = detail::Is_Type_Info_Object<T>;

struct Any {
    void *ptr             = nullptr;
    const Type_Info *info = nullptr;

    constexpr Any() noexcept = default;

    template <Is_Any_Value T>
    constexpr Any(T *value) noexcept
            : ptr(detail::get_any_address(value))
            , info(get_type_info<T>()) {
        NOSTD_ASSERT(value != nullptr);
    }

    // Not explicit, so `foo(array)` is rejected instead of decaying to a
    // pointer to the first element and dropping the bound. Pass &array.
    template <typename T, usize N>
    constexpr Any(T (&)[N]) = delete;

    // A function has no object address. Point Any at a function-pointer object.
    template <typename Return, typename... Parameters>
    constexpr Any(Return (&)(Parameters...)) = delete;
};

template <Is_Any_Value T>
[[nodiscard]] constexpr Any create_any(T *value) noexcept {
    return {value};
}

template <typename T, usize N>
constexpr Any create_any(T (&)[N]) = delete;

template <typename Return, typename... Parameters>
constexpr Any create_any(Return (&)(Parameters...)) = delete;

// Returns the address when `any` holds a T. Returns nullptr on a type mismatch.
template <Is_Any_Value T>
[[nodiscard]] constexpr T *try_cast(const Any &any) noexcept {
    if (!detail::is_exact_type<T>(any.info) || any.ptr == nullptr) return nullptr;
    return static_cast<T *>(any.ptr);
}

// Panics when `any` does not hold a T. The assertion names both type hashes.
template <Is_Any_Value T>
[[nodiscard]] constexpr T *cast(const Any &any) noexcept {
    if (!detail::is_exact_type<T>(any.info)) [[unlikely]] {
        NOSTD_ASSERT(
                false,
                "Any cast wanted % (hash %), held hash %!",
                get_qualified_type_name<T>().data,
                static_cast<u64>(create_type_index<T>().hash),
                static_cast<u64>(create_type_index(any.info).hash));
        NOSTD_PANIC("Any cast type mismatch!");
        return nullptr;
    }
    if (any.ptr == nullptr) return nullptr;
    return static_cast<T *>(any.ptr);
}

constexpr void reset(Any *any) noexcept {
    NOSTD_ASSERT(any != nullptr);
    any->ptr   = nullptr;
    any->info  = nullptr;
}

[[nodiscard]] constexpr bool operator==(const Any &left, const Any &right) noexcept {
    return left.ptr == right.ptr && create_type_index(left.info) == create_type_index(right.info);
}

[[nodiscard]] constexpr bool operator!=(const Any &left, const Any &right) noexcept {
    return !(left == right);
}

[[nodiscard]] constexpr bool is_empty(const Any &any) noexcept {
    return is_empty(any.info);
}

template <Is_Any_Value T>
[[nodiscard]] constexpr bool is_type(const Any &any) noexcept {
    return detail::is_exact_type<T>(any.info);
}

[[nodiscard]] constexpr u64 hash(const Any &any) noexcept {
    return hash_fields(any.ptr, create_type_index(any.info));
}

} // namespace nostd
