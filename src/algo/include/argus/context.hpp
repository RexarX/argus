#pragma once

#include <nostd/mem/allocator.hpp>

namespace argus {

/// @brief Settings for algorithm allocations that outlive the call.
/// @details Scratch buffers use the Argus default allocator.
struct Context {
    nostd::Allocator allocator;
};

}
