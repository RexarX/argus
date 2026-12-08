#include <nostd/mem/common.hpp>

#include <nostd/types.hpp>

#include "../check.hpp"

using namespace nostd;

namespace {

constexpr bool memory_elements_work() noexcept {
    int values[6] = {1, 2, 3, 4, 5, 6};
    if (!elements_overlap(values, 3, values + 2, 2)) return false;
    if (elements_overlap(values, 2, values + 2, 2)) return false;
    if (elements_overlap(static_cast<int *>(nullptr), 0, values, 2)) return false;

    usize sum = 1;
    if (!add_sizes(3, 4, &sum) || sum != 7) return false;
    usize kept = 9;
    if (add_sizes(USIZE_MAX, 1, &kept) || kept != 9) return false;

    usize product = 5;
    if (multiply_sizes(USIZE_MAX, 2, &product) || product != 5) return false;
    if (!multiply_sizes(4, 8, &product) || product != 32) return false;

    if (grow_capacity(0, 1, 8) != 8) return false;
    if (grow_capacity(8, 9, 8) != 16) return false;
    if (grow_capacity(8, 20, 8) != 20) return false;
    if (grow_capacity(USIZE_MAX, 1, 8) != USIZE_MAX) return false;
    return true;
}

bool memory_bytes_work() noexcept {
    u8 source[4]      = {1, 2, 3, 4};
    u8 destination[4] = {};
    copy_memory(destination, source, 4);
    if (destination[0] != 1 || destination[3] != 4) return false;
    copy_memory(destination, destination, 4);
    if (destination[0] != 1) return false;

    move_memory(destination, source, 4);
    if (destination[1] != 2 || destination[3] != 4) return false;

    u8 backward[6] = {1, 2, 3, 4, 5, 6};
    move_memory(backward + 2, backward, 4);
    if (backward[2] != 1 || backward[3] != 2 || backward[4] != 3 || backward[5] != 4) return false;

    u8 forward[6] = {1, 2, 3, 4, 5, 6};
    move_memory(forward, forward + 2, 4);
    if (forward[0] != 3 || forward[1] != 4 || forward[2] != 5 || forward[3] != 6) return false;

    fill_memory(destination, 9, 4);
    if (destination[0] != 9 || destination[3] != 9) return false;
    fill_memory(destination, 1, 0);
    if (destination[0] != 9) return false;

    if (!ranges_overlap(backward, 4, backward + 2, 2)) return false;
    if (ranges_overlap(backward, 2, backward + 2, 2)) return false;
    if (ranges_overlap(static_cast<u8 *>(nullptr), 4, backward, 2)) return false;
    if (ranges_overlap(source, 4, destination, 4)) return false;

    fill_poison(destination, 1);
    if (destination[0] != POISON_FILL || destination[1] != 9) return false;
    return true;
}

} // namespace

void test_common() {
    CHECK(memory_elements_work());
    CHECK(is_power_of_two(1));
    CHECK(is_power_of_two(16));
    CHECK(!is_power_of_two(0));
    CHECK(!is_power_of_two(24));
    CHECK(align_forward(usize{13}, usize{8}) == 16);
    CHECK(align_forward(usize{16}, usize{8}) == 16);
    CHECK(is_aligned(reinterpret_cast<void *>(uptr{32}), 16));

    usize product = 5;
    CHECK(!multiply_sizes(USIZE_MAX, 2, &product));
    CHECK(product == 5);
    CHECK(multiply_sizes(4, 8, &product) && product == 32);

    int source[3] = {1, 2, 3};
    CHECK(elements_overlap(source, 2, source + 1, 2));
    CHECK(!elements_overlap(source, 1, source + 1, 1));
    CHECK(memory_bytes_work());

    u8 bytes[6]       = {};
    u8 byte_source[4] = {1, 2, 3, 4};
    copy_memory(bytes, byte_source, 4);
    CHECK(bytes[0] == 1 && bytes[3] == 4);
    move_memory(bytes + 2, bytes, 4);
    CHECK(bytes[2] == 1 && bytes[5] == 4);
    fill_memory(bytes, 0x7F, 2);
    CHECK(bytes[0] == 0x7F && bytes[1] == 0x7F && bytes[2] == 1);
    fill_poison(bytes, 1);
    CHECK(bytes[0] == POISON_FILL);
    CHECK(ranges_overlap(bytes, 4, bytes + 2, 2));
    CHECK(!ranges_overlap(bytes, 2, bytes + 2, 2));
    CHECK(!ranges_overlap(byte_source, 4, bytes, 4));
}
