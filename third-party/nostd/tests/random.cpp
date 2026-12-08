#include <nostd/random.hpp>

#include "check.hpp"

using namespace nostd;

static_assert(create_random_state(42).s[0] == 0xbdd732262feb6e95ull);
static_assert(create_random_state(42).s[1] == 0x28efe333b266f103ull);

namespace {

[[nodiscard]] constexpr u64 first_draw() noexcept {
    Random_State state = create_random_state(42);
    return get_random_u64(&state);
}

} // namespace

static_assert(first_draw() == 0xd0764d4f4476689full);

void test_random() {
    Random_State state = create_random_state(42);
    CHECK(get_random_u64(&state) == 0xd0764d4f4476689full);
    CHECK(get_random_u64(&state) == 0x519e4174576f3791ull);
    CHECK(get_random_u64(&state) == 0xfbe07cfb0c24ed8cull);
    CHECK(get_random_u64(&state) == 0xb37d9f600cd835b8ull);

    Random_State jumped = create_random_state(42);
    jump(&jumped);
    CHECK(jumped.s[0] != create_random_state(42).s[0]);

    Random_State range = create_random_state(7);
    bool saw[11] = {};
    for (u32 index = 0; index < 400; index += 1) {
        const s32 value = get_random_range(&range, s32{0}, s32{10});
        CHECK(value >= 0 && value <= 10);
        saw[value] = true;
        const f64 unit = get_random_f64(&range);
        CHECK(unit >= 0.0 && unit < 1.0);
        const f32 span = get_random_range(&range, 2.0f, -2.0f);
        CHECK(span >= -2.0f && span < 2.0f);
    }
    for (u32 index = 0; index < 11; index += 1) {
        CHECK(saw[index]);
    }
    CHECK(get_random_range(&range, 4, 4) == 4);
    CHECK(get_random_range(&range, u8{200}, u8{210}) >= 200);

    s32 values[5] = {1, 2, 3, 4, 5};
    shuffle(&range, create_slice(values, 5));
    bool present[6] = {};
    for (u32 index = 0; index < 5; index += 1) {
        CHECK(values[index] >= 1 && values[index] <= 5);
        present[values[index]] = true;
    }
    for (u32 index = 1; index <= 5; index += 1) {
        CHECK(present[index]);
    }
    CHECK(pick_random(&range, Slice<s32>{}) == nullptr);
    CHECK(pick_random(&range, create_slice(values, 5)) != nullptr);

    set_random_seed(99);
    CHECK(get_random_seed() == 99);
    const u64 direct = get_random_u64(get_random_state());
    set_random_seed(99);
    CHECK(get_random_u64() == direct);

    u8 secure[32] = {};
    fill_secure_random(secure, sizeof(secure));
    bool any = false;
    for (u32 index = 0; index < sizeof(secure); index += 1) {
        if (secure[index] != 0) any = true;
    }
    CHECK(any);
    CHECK(try_fill_secure_random(nullptr, 4) == false);
    CHECK(try_fill_secure_random(secure, 0));
    const u64 secret = get_secure_random_u64();
    CHECK(secret != 0 || get_secure_random_u64() != 0);
    const u32 bounded = get_secure_random_range(u32{3}, u32{9});
    CHECK(bounded >= 3 && bounded <= 9);
}
