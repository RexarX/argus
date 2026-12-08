#include <nostd/mem/aligned_alloc.hpp>

#include <nostd/mem/common.hpp>
#include <nostd/types.hpp>

#include "../check.hpp"

using namespace nostd;

void test_aligned_alloc() {
    CHECK(aligned_allocate(0, 64) == nullptr);
    aligned_free(nullptr);

    void *memory = aligned_allocate(32, 64);
    CHECK(memory != nullptr);
    CHECK(is_aligned(memory, 64));
    static_cast<u8 *>(memory)[0]  = 9;
    static_cast<u8 *>(memory)[31] = 4;

    void *resized = aligned_resize(memory, 32, 128, 64);
    CHECK(resized != nullptr);
    CHECK(is_aligned(resized, 64));
    CHECK(static_cast<u8 *>(resized)[0] == 9);
    CHECK(static_cast<u8 *>(resized)[31] == 4);
    aligned_free(resized);

    void *from_null = aligned_resize(nullptr, 0, 16, DEFAULT_ALIGNMENT);
    CHECK(from_null != nullptr);
    aligned_free(from_null);
}
