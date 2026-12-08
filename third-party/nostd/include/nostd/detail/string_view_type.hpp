#pragma once

#include <nostd/assert.hpp>
#include <nostd/panic.hpp>
#include <nostd/types.hpp>

namespace nostd {

template <typename T>
[[nodiscard]] constexpr usize cstring_length(const T *cstring) noexcept {
    if (cstring == nullptr) [[unlikely]] {
        return 0;
    }

    usize count = 0;
    while (cstring[count] != T{}) {
        count += 1;
    }
    return count;
}

template <typename T>
struct Basic_String_View {
    const T *data = nullptr;
    usize size    = 0;

    constexpr Basic_String_View() noexcept = default;

    template <usize N>
    constexpr Basic_String_View(const T (&literal)[N]) noexcept
            : data(literal)
            , size(literal[N - 1] == T{} ? N - 1 : N) {}

    constexpr Basic_String_View(const T *cstring) noexcept
            : data(cstring)
            , size(cstring_length(cstring)) {}

    [[nodiscard]] constexpr const T &operator[](usize index) const noexcept;
};

using String_View   = Basic_String_View<char>;
using String_View8  = Basic_String_View<char8>;
using String_View16 = Basic_String_View<char16>;
using String_View32 = Basic_String_View<char32>;
using String_ViewW  = Basic_String_View<wchar>;

template <typename T>
[[nodiscard]] constexpr auto create_string_view(
        const T *data,
        usize size) noexcept -> Basic_String_View<T> {
    NOSTD_ASSERT(data != nullptr || size == 0);

    Basic_String_View<T> view{};
    view.data = data;
    view.size = size;
    return view;
}

template <typename T>
[[nodiscard]] constexpr const T &Basic_String_View<T>::operator[](usize index) const noexcept {
    NOSTD_ASSERT(data != nullptr);
    if (index >= size) [[unlikely]] {
        NOSTD_ASSERT(false, "String view index (%) is out of bounds (size: %)!", index, size);
        NOSTD_PANIC("String view index is out of bounds!");
    }
    return data[index];
}

template <typename T>
[[nodiscard]] constexpr bool is_empty(Basic_String_View<T> view) noexcept {
    return view.data == nullptr || view.size == 0;
}

template <typename T>
[[nodiscard]] constexpr const T *try_get(Basic_String_View<T> view, usize index) noexcept {
    if (index >= view.size) return nullptr;
    NOSTD_ASSERT(view.data != nullptr);
    return view.data + index;
}

template <typename T>
[[nodiscard]] constexpr const T *begin(Basic_String_View<T> view) noexcept {
    return view.data;
}

template <typename T>
[[nodiscard]] constexpr const T *end(Basic_String_View<T> view) noexcept {
    if (view.data == nullptr) return nullptr;
    return view.data + view.size;
}

} // namespace nostd
