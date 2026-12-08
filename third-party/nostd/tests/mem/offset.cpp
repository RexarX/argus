#include <nostd/mem/offset.hpp>

#include <nostd/mem/allocator.hpp>
#include <nostd/types.hpp>

#include "../check.hpp"

using namespace nostd;

void test_offset() {
    Offset offset{};
    init(&offset, 4096, 128);
    CHECK(is_empty(offset));
    CHECK(get_size(offset) == 4096);
    CHECK(get_free_bytes(offset) == 4096);
    CHECK(!is_valid(Offset_Allocation{}));

    Offset_Allocation first = allocate(&offset, 100);
    CHECK(is_valid(first));
    CHECK(first.offset == 0);
    CHECK(get_allocation_size(offset, first) == 100);
    CHECK(!is_empty(offset));

    Offset_Allocation second = allocate(&offset, 50);
    CHECK(is_valid(second));
    CHECK(second.offset == 100);
    free(&offset, first);
    free(&offset, second);
    CHECK(is_empty(offset));
    CHECK(get_free_bytes(offset) == 4096);
    free(&offset, Offset_Allocation{});

    Offset_Allocation parts[8] = {};
    for (u32 index = 0; index < 8; index += 1) {
        parts[index] = allocate(&offset, 32);
        CHECK(is_valid(parts[index]));
    }
    for (u32 index = 0; index < 8; index += 2) {
        free(&offset, parts[index]);
    }
    for (u32 index = 1; index < 8; index += 2) {
        free(&offset, parts[index]);
    }
    CHECK(is_empty(offset));
    CHECK(get_free_bytes(offset) == 4096);

    Offset_Report report = get_report(offset);
    CHECK(report.free_bytes == 4096);
    CHECK(report.largest_free_region > 0);
    Offset_Report_Full full = get_full_report(offset);
    usize region_count      = 0;
    for (u32 index = 0; index < OFFSET_LEAF_BIN_COUNT; index += 1) {
        region_count += full.free_regions[index].count;
    }
    CHECK(region_count == 1);

    Offset_Allocation whole = allocate(&offset, 4096);
    CHECK(is_valid(whole));
    CHECK(!is_valid(allocate(&offset, 1)));
    reset(&offset);
    CHECK(is_empty(offset));
    CHECK(get_free_bytes(offset) == 4096);
    destroy(&offset);

    Offset packed{};
    init(&packed, 192, 32);
    Offset_Allocation left   = allocate(&packed, 64);
    Offset_Allocation middle = allocate(&packed, 64);
    Offset_Allocation right  = allocate(&packed, 64);
    CHECK(is_valid(left) && is_valid(middle) && is_valid(right));
    CHECK(!is_valid(allocate(&packed, 1)));
    free(&packed, middle);
    free(&packed, left);
    Offset_Allocation merged = allocate(&packed, 128);
    CHECK(is_valid(merged));
    CHECK(merged.offset == 0);
    CHECK(get_allocation_size(packed, merged) == 128);
    free(&packed, merged);
    free(&packed, right);
    CHECK(get_free_bytes(packed) == 192);
    CHECK(is_empty(packed));
    destroy(&packed);
}
