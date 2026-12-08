#include <nostd/bit.hpp>
#include <nostd/types.hpp>

#include "check.hpp"

using namespace nostd;

constexpr bool bit_counts_work() noexcept {
    if (count_leading_zeros(u32{0}) != 32) return false;
    if (count_leading_zeros(u32{1}) != 31) return false;
    if (count_leading_zeros(u32{0x10u}) != 27) return false;
    if (count_leading_zeros(u32{0x80000000u}) != 0) return false;
    if (count_trailing_zeros(u32{0}) != 32) return false;
    if (count_trailing_zeros(u32{1}) != 0) return false;
    if (count_trailing_zeros(u32{0x10u}) != 4) return false;
    if (count_trailing_zeros(u32{0x80000000u}) != 31) return false;

    if (count_leading_zeros(u64{0}) != 64) return false;
    if (count_leading_zeros(u64{1}) != 63) return false;
    if (count_leading_zeros(u64{1} << 32) != 31) return false;
    if (count_leading_zeros(u64{0x8000000000000000ull}) != 0) return false;
    if (count_trailing_zeros(u64{0}) != 64) return false;
    if (count_trailing_zeros(u64{1}) != 0) return false;
    if (count_trailing_zeros(u64{1} << 32) != 32) return false;
    if (count_trailing_zeros(u64{0x8000000000000000ull}) != 63) return false;

    if (count_leading_zeros(u8{0}) != 8) return false;
    if (count_leading_zeros(u8{1}) != 7) return false;
    if (count_leading_zeros(u8{0x80}) != 0) return false;
    if (count_trailing_zeros(u8{0}) != 8) return false;
    if (count_trailing_zeros(u8{0x80}) != 7) return false;
    if (count_leading_zeros(u16{0x00FF}) != 8) return false;
    if (count_trailing_zeros(u16{0x0100}) != 8) return false;
    if (count_leading_ones(u32{0xFFFFFFFFu}) != 32) return false;
    if (count_trailing_ones(u64{0xFFFFFFFFFFFFFFFFull}) != 64) return false;
    if (count_leading_zeros(static_cast<unsigned long>(0)) != sizeof(unsigned long) * 8) return false;

    if (count_leading_ones(u8{0}) != 0) return false;
    if (count_leading_ones(u8{0xFF}) != 8) return false;
    if (count_leading_ones(u8{0xF0}) != 4) return false;
    if (count_trailing_ones(u8{0}) != 0) return false;
    if (count_trailing_ones(u8{0xFF}) != 8) return false;
    if (count_trailing_ones(u8{0x0F}) != 4) return false;
    if (count_leading_ones(u32{0x80000000u}) != 1) return false;
    if (count_trailing_ones(u32{0x00000001u}) != 1) return false;
    if (count_leading_ones(u64{0xFFFFFFFFFFFFFFFFull}) != 64) return false;
    return true;
}

void test_bit() {
    CHECK(bit_counts_work());

    constexpr f64 value = bit_cast<f64>(u64{0x3FF0000000000000ull});
    CHECK(value == 1.0);
    CHECK(bit_cast<u64>(value) == 0x3FF0000000000000ull);
}
