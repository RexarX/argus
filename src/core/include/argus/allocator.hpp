#pragma once

#include <argus/platform.h>
#include <nostd/mem/allocator.hpp>

namespace argus {

ARGUS_API extern const nostd::Allocator MIMALLOC_ALLOCATOR;

[[nodiscard]] ARGUS_API nostd::Allocator get_default_allocator() noexcept;

}
