#include <nostd/bit_set.hpp>
#include <nostd/hash.hpp>
#include <nostd/meta.hpp>
#include <nostd/types.hpp>

#include "check.hpp"

using namespace nostd;

static constexpr bool bit_set_works() noexcept {
    Bit_Set<17> set;
    const Bit_Set<17> empty;
    if (set != empty || set[0] || set[16]) return false;

    set_bit(&set, 7);
    set_bit(&set, 8);
    set_bit(&set, 16);
    if (!set[7] || !set[8] || !set[16] || set[6] || set[9]) return false;
    if (set == empty || hash(set) == hash(empty)) return false;

    set_bit(&set, 8, false);
    const Bit_Set<17> &view = set;
    usize index             = 0;
    for (bool bit : view) {
        if (bit != (index == 7 || index == 16)) return false;
        index += 1;
    }
    if (index != 17) return false;

    auto iterator = begin(view);
    if (iterator == end(view)) return false;
    const auto previous = iterator++;
    if (previous.index != 0 || iterator.index != 1 || *previous) return false;
    ++iterator;
    if (iterator.index != 2) return false;
    const auto advanced = iterator + 5;
    if (advanced.index != 7 || !*advanced || iterator.index != 2) return false;
    if ((end(view) - 1).index != 16 || !*(end(view) - 1)) return false;
    if ((begin(view) + 17) != end(view) || (end(view) - 17) != begin(view)) return false;

    auto with_padding = set;
    with_padding.bytes[2] |= 0xFEu;
    if (with_padding != set || Default_Hash{}(with_padding) != hash(set)) return false;
    set_bit(&with_padding, 16, false);
    if (with_padding == set || hash(with_padding) == hash(set)) return false;

    clear(&with_padding);
    return with_padding == empty && with_padding.bytes[2] == 0 && hash(with_padding) == hash(empty);
}

static_assert(Is_Trivial_Value<Bit_Set<17>>);
static_assert(Is_Hashable<Bit_Set<17>>);
static_assert(sizeof(Bit_Set<17>) == 3);
static_assert(Bit_Set<8>{{0x80u}}[7]);
static_assert(Bit_Set<8>{{0x80u}} != Bit_Set<8>{});
static_assert(hash(Bit_Set<8>{{0x80u}}) != hash(Bit_Set<8>{}));
static_assert(hash(Bit_Set<1>{}) != hash(Bit_Set<8>{}));
static_assert(bit_set_works());

void test_bit_set() {
    CHECK(bit_set_works());
}
