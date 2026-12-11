#pragma once

#include <argus/sim/id.h>

namespace argus::binding {

template <typename T>
inline Argus_Id to_id(T handle) noexcept {
    if (!is_valid(handle)) return {};
    return {handle.index, handle.generation};
}

template <typename T>
inline T from_id(Argus_Id id) noexcept {
    return {id.index, id.generation};
}

}
