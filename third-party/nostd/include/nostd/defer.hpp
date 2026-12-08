#pragma once

#include <nostd/compiler.hpp>
#include <nostd/macro.hpp>

namespace nostd::detail {

template <typename F>
struct Defer {
    F func;

    constexpr explicit Defer(F function) noexcept : func(static_cast<F &&>(function)) {}
    Defer(const Defer &) = delete;
    Defer(Defer &&)      = delete;
    constexpr ~Defer() noexcept { func(); }

    Defer &operator=(const Defer &) = delete;
    Defer &operator=(Defer &&)      = delete;
};

struct Defer_Helper {};

template <typename F>
constexpr auto operator+(Defer_Helper /*helper*/, F func) noexcept -> Defer<F> {
    return Defer<F>{static_cast<F &&>(func)};
}

} // namespace nostd::detail

#define defer \
    const auto NOSTD_ANONYMOUS_VAR(_defer_) = ::nostd::detail::Defer_Helper{} + [&]() NOSTD_ALWAYS_INLINE
#define defer_call(callable) \
    const auto NOSTD_ANONYMOUS_VAR(_defer_) = ::nostd::detail::Defer{callable}
