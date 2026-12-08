#pragma once

#include <nostd/mem/aligned_alloc.hpp>
#include <nostd/platform.hpp>
#include <nostd/types.hpp>

// TLSF-style offset allocator, 256 bins (3-bit mantissa, 5-bit exponent).
// Based on Sebastian Aaltonen's OffsetAllocator (MIT License, 2023).
// Copyright (c) 2023 Sebastian Aaltonen
//
// Permission is hereby granted, free of charge, to any person obtaining a copy
// of this software and associated documentation files (the "Software"), to deal
// in the Software without restriction, including without limitation the rights
// to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
// copies of the Software, and to permit persons to whom the Software is
// furnished to do so, subject to the following conditions:
//
// The above copyright notice and this permission notice shall be included in all
// copies or substantial portions of the Software.

namespace nostd {

inline constexpr u32 OFFSET_TOP_BIN_COUNT    = 32;
inline constexpr u32 OFFSET_BINS_PER_LEAF    = 8;
inline constexpr u32 OFFSET_TOP_BIN_SHIFT    = 3;
inline constexpr u32 OFFSET_LEAF_BIN_MASK    = 0x7;
inline constexpr u32 OFFSET_LEAF_BIN_COUNT   = OFFSET_TOP_BIN_COUNT * OFFSET_BINS_PER_LEAF;
inline constexpr u32 OFFSET_DEFAULT_MAX_ALLOCATIONS = 128u * 1024u;
inline constexpr u32 OFFSET_NO_SPACE         = 0xFFFFFFFFu;

static_assert(OFFSET_BINS_PER_LEAF == (1u << OFFSET_TOP_BIN_SHIFT));
static_assert(OFFSET_LEAF_BIN_COUNT == 256u);

// A range inside [0, size). Freeing needs `metadata`, so this is not an Allocator_Proc.
struct Offset_Allocation {
    u32 offset   = OFFSET_NO_SPACE;
    u32 metadata = OFFSET_NO_SPACE;
};

[[nodiscard]] constexpr bool operator==(Offset_Allocation left, Offset_Allocation right) noexcept {
    return left.offset == right.offset && left.metadata == right.metadata;
}

[[nodiscard]] constexpr bool operator!=(Offset_Allocation left, Offset_Allocation right) noexcept {
    return !(left == right);
}

[[nodiscard]] constexpr bool is_valid(Offset_Allocation allocation) noexcept {
    return allocation.offset != OFFSET_NO_SPACE;
}

struct Offset_Report {
    u32 free_bytes          = 0;
    u32 largest_free_region = 0;
};

struct Offset_Report_Full {
    struct Region {
        u32 size  = 0;
        u32 count = 0;
    };

    Region free_regions[OFFSET_LEAF_BIN_COUNT] = {};
};

// O(1) allocator over a [0, size) range. Metadata lives in `backing`, not in the range.
struct Offset {
    u8 *storage                            = nullptr;
    u32 *free_nodes                        = nullptr;
    u32 bin_indices[OFFSET_LEAF_BIN_COUNT] = {};
    u32 size                               = 0;
    u32 max_allocations                    = 0;
    u32 free_bytes                         = 0;
    u32 used_bins_top                      = 0;
    u32 free_offset                        = 0;
    u32 used_count                         = 0;
    u8 used_bins[OFFSET_TOP_BIN_COUNT]     = {};
    Allocator backing;
};

NOSTD_API void init(
        Offset *offset,
        u32 size,
        u32 max_allocations = OFFSET_DEFAULT_MAX_ALLOCATIONS,
        Allocator backing = HEAP_ALLOCATOR) noexcept;

NOSTD_API void destroy(Offset *offset) noexcept;
NOSTD_API void reset(Offset *offset) noexcept;

[[nodiscard]] NOSTD_API Offset_Allocation allocate(Offset *offset, u32 size) noexcept;
NOSTD_API void free(Offset *offset, Offset_Allocation allocation) noexcept;

[[nodiscard]] constexpr bool is_empty(const Offset &offset) noexcept { return offset.used_count == 0; }

[[nodiscard]] NOSTD_API u32 get_allocation_size(const Offset &offset, Offset_Allocation allocation) noexcept;
[[nodiscard]] NOSTD_API Offset_Report get_report(const Offset &offset) noexcept;
[[nodiscard]] NOSTD_API Offset_Report_Full get_full_report(const Offset &offset) noexcept;

[[nodiscard]] constexpr u32 get_size(const Offset &offset) noexcept { return offset.size; }
[[nodiscard]] constexpr u32 get_free_bytes(const Offset &offset) noexcept { return offset.free_bytes;}

} // namespace nostd
