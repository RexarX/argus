#pragma once

#include <argus/detail/nostd_types.hpp>

namespace argus {

/// @brief Inclusive range of one search dimension.
struct Bound {
    f32 min = 0.0F;
    f32 max = 0.0F;
};

[[nodiscard]] constexpr bool operator==(const Bound& a,
                                        const Bound& b) noexcept {
    return a.min == b.min && a.max == b.max;
}

}
