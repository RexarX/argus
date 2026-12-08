#pragma once

#include <nostd/assert.hpp>
#include <nostd/meta.hpp>
#include <nostd/panic.hpp>
#include <nostd/type_info.hpp>

namespace nostd {

namespace detail {

template <Is_Type_Info_Object T>
[[nodiscard]] consteval auto get_erased_null_pointer() noexcept {
    if constexpr (Is_Same<T, const volatile T>) {
        return static_cast<const volatile void *>(nullptr);
    } else if constexpr (Is_Same<T, const T>) {
        return static_cast<const void *>(nullptr);
    } else if constexpr (Is_Same<T, volatile T>) {
        return static_cast<volatile void *>(nullptr);
    } else {
        return static_cast<void *>(nullptr);
    }
}

template <Is_Type_Info_Object T>
using Erased_Pointer = decltype(get_erased_null_pointer<T>());

} // namespace detail

// The descriptor must describe the live object at address. Its identity is local to one linked image.
template <detail::Is_Type_Info_Object T>
[[nodiscard]] constexpr T *try_cast(detail::Erased_Pointer<T> address, const Type_Info *info) noexcept {
    if (address == nullptr || !detail::is_exact_type<T>(info)) return nullptr;
    return static_cast<T *>(address);
}

template <detail::Is_Type_Info_Object T>
[[nodiscard]] constexpr T *cast(detail::Erased_Pointer<T> address, const Type_Info *info) noexcept {
    T *result = try_cast<T>(address, info);
    if (result == nullptr) [[unlikely]] {
        NOSTD_ASSERT(result != nullptr,
                     "Reflection cast wanted %, held hash % (null address: %)!",
                     get_qualified_type_name<T>().data,
                     create_type_index(info).hash,
                     address == nullptr);
        NOSTD_PANIC("Reflection cast failed!");
    }
    return result;
}

// A library-produced integer descriptor points to the first member of this record.
[[nodiscard]] inline const Integer_Type_Info *try_get_integer_type_info(const Type_Info *info) noexcept {
    static_assert(__is_standard_layout(Integer_Type_Info), "Integer_Type_Info must be standard layout!");
    if (info == nullptr || info->type != Type_Info_Tag::INTEGER) return nullptr;
    return reinterpret_cast<const Integer_Type_Info *>(info);
}

} // namespace nostd
