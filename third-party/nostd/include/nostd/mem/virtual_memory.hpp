#pragma once

#include <nostd/platform.hpp>
#include <nostd/types.hpp>

namespace nostd {

// Reserves address space with no access. `size` is rounded up to the
// allocation granularity. Returns null when the operating system refuses.
[[nodiscard]] NOSTD_API void *reserve_virtual_memory(usize size) noexcept;

// Makes `[memory, memory + size)` readable and writable. Both ends must be
// inside a reservation, and `memory` must be page aligned.
[[nodiscard]] NOSTD_API bool commit_virtual_memory(void *memory, usize size) noexcept;

// Drops the physical pages and returns the range to no access. The reservation stays.
NOSTD_API void decommit_virtual_memory(void *memory, usize size) noexcept;

// Returns the whole reservation to the operating system. `memory` is the base
// from reserve_virtual_memory. `size` is ignored on Windows, where the whole
// reservation is released at once.
NOSTD_API void release_virtual_memory(void *memory, usize size) noexcept;

// The operating system's page size. A reservation is aligned to this, and on
// Windows also to the 64 KiB allocation granularity.
[[nodiscard]] NOSTD_API usize get_page_size() noexcept;

} // namespace nostd
