#include <nostd/random.hpp>

#include <nostd/atomic.hpp>
#include <nostd/native.hpp>
#include <nostd/panic.hpp>

namespace nostd {

namespace {

[[nodiscard]] u64 make_process_seed() noexcept {
    u64 seed = 0;
    const bool ok = native::fill_secure_random(&seed, sizeof(seed));
    if (!ok || seed == 0) seed = 0x6A09E667F3BCC909ull;
    return seed;
}

// Other threads read the seed while set_random_seed writes it.
u64 g_seed         = make_process_seed();
u32 g_thread_count = 0;

struct Thread_Random {
    Random_State state = {};
    bool ready         = false;
};

thread_local Thread_Random g_thread{};

} // namespace

void set_random_seed(u64 seed) noexcept {
    atomic_store(&g_seed, seed, Memory_Order::RELEASE);
    g_thread.state = create_random_state(seed);
    g_thread.ready = true;
}

u64 get_random_seed() noexcept {
    return atomic_load(&g_seed, Memory_Order::ACQUIRE);
}

Random_State *get_random_state() noexcept {
    if (!g_thread.ready) {
        const u32 index = atomic_add(&g_thread_count, 1u, Memory_Order::RELAXED);
        const u64 seed  = atomic_load(&g_seed, Memory_Order::ACQUIRE);
        g_thread.state  = create_random_state(seed);
        for (u32 step = 0; step < index; step += 1) {
            jump(&g_thread.state);
        }
        g_thread.ready = true;
    }
    return &g_thread.state;
}

bool try_fill_secure_random(void *data, usize size) noexcept {
    if (size == 0) return true;
    if (data == nullptr) [[unlikely]] {
        return false;
    }
    return native::fill_secure_random(data, size);
}

void fill_secure_random(void *data, usize size) noexcept {
    if (try_fill_secure_random(data, size)) [[likely]] {
        return;
    }
    NOSTD_PANIC("Secure random failed!");
}

u64 get_secure_random_u64() noexcept {
    u64 value = 0;
    fill_secure_random(&value, sizeof(value));
    return value;
}

} // namespace nostd
