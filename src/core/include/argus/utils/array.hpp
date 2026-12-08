#pragma once

#include <argus/detail/nostd_types.hpp>

#include <nostd/array.hpp>
#include <nostd/checked.hpp>

namespace argus {

template <nostd::Is_Trivial_Value T>
[[nodiscard]] constexpr bool try_reserve_growing(nostd::Array<T>* array,
                                                 usize capacity) noexcept {
    NOSTD_ASSERT(array != nullptr);
    return capacity <= array->capacity ||
           nostd::try_reserve(array,
                              nostd::grow_capacity(array->capacity, capacity,
                                                   nostd::ARRAY_MIN_CAPACITY));
}

template <nostd::Is_Trivial_Value T>
[[nodiscard]] constexpr bool try_resize(nostd::Array<T>* array,
                                        usize size) noexcept {
    NOSTD_ASSERT(array != nullptr);

    if (!try_reserve_growing(array, size)) return false;
    nostd::resize(array, size);
    return true;
}

template <nostd::Is_Trivial_Value T>
[[nodiscard]] constexpr bool try_append(nostd::Array<T>* array,
                                        T value) noexcept {
    NOSTD_ASSERT(array != nullptr);
    usize size = 0;
    if (!nostd::try_add(&size, array->size, usize{1}) ||
        !try_reserve_growing(array, size)) {
        return false;
    }
    array->data[array->size] = value;
    array->size              = size;
    return true;
}

}
