#include <nostd/mem/allocator.hpp>

#include <nostd/mem/common.hpp>
#include <nostd/mem/aligned_alloc.hpp>
#include <nostd/types.hpp>

#include "../check.hpp"

using namespace nostd;

namespace {

struct Counting {
    usize allocations = 0;
    usize frees       = 0;
    usize free_alls   = 0;
    u8 storage[128]   = {};
    usize offset      = 0;
};

void *counting_proc(
        Allocator_Mode mode,
        usize size,
        [[maybe_unused]] usize old_size,
        [[maybe_unused]] usize alignment,
        [[maybe_unused]] void *old_memory,
        void *data) noexcept {
    auto *counting = static_cast<Counting *>(data);
    switch (mode) {
        using enum Allocator_Mode;
        case ALLOCATE: {
            counting->allocations += 1;
            if (counting->offset > sizeof(counting->storage) || size > sizeof(counting->storage) - counting->offset) {
                return nullptr;
            }
            void *memory = counting->storage + counting->offset;
            counting->offset += size;
            return memory;
        }
        case FREE:
            counting->frees += 1;
            return nullptr;
        case FREE_ALL:
            counting->free_alls += 1;
            counting->offset = 0;
            return nullptr;
        case RESIZE: return nullptr;
        case GET_CAPS:
            return reinterpret_cast<void *>(static_cast<uptr>(static_cast<u32>(Allocator_Caps::FREE | Allocator_Caps::FREE_ALL)));
        }
    return nullptr;
}

bool bytes_are(const void *memory, usize size, u8 value) noexcept {
    auto *bytes = static_cast<const u8 *>(memory);
    for (usize index = 0; index < size; index += 1) {
        if (bytes[index] != value) return false;
    }
    return true;
}

} // namespace

void test_allocator() {
    const Allocator_Caps caps = Allocator_Caps::FREE | Allocator_Caps::FREE_ALL;
    CHECK(has_caps(caps, Allocator_Caps::FREE));
    CHECK(!has_caps(caps, Allocator_Caps::MULTIPLE_THREADS));
    CHECK((caps & Allocator_Caps::FREE) == Allocator_Caps::FREE);

    reset_allocator();
    CHECK(is_valid(get_allocator()));
    CHECK(get_allocator().proc == aligned_allocator_proc);
    CHECK(get_allocator().data == nullptr);
    CHECK(has_caps(HEAP_ALLOCATOR, Allocator_Caps::FREE));
    CHECK(has_caps(HEAP_ALLOCATOR, Allocator_Caps::MULTIPLE_THREADS));
    CHECK(!has_caps(HEAP_ALLOCATOR, Allocator_Caps::FREE_ALL));
    CHECK(!has_caps(HEAP_ALLOCATOR, Allocator_Caps::RESIZE_IN_PLACE));

    CHECK(allocate(0) == nullptr);
    CHECK(allocate(HEAP_ALLOCATOR, 0, 64) == nullptr);
    nostd::free(static_cast<void *>(nullptr));

    void *memory = allocate(32);
    CHECK(memory != nullptr);
    CHECK(is_aligned(memory, DEFAULT_ALIGNMENT));
    CHECK(bytes_are(memory, 32, 0));
    auto *bytes = static_cast<u8 *>(memory);
    bytes[0]    = 42;
    bytes[31]   = 7;
    void *grown = resize(memory, 32, 64);
    CHECK(grown != nullptr);
    auto *grown_bytes = static_cast<u8 *>(grown);
    CHECK(grown_bytes[0] == 42);
    CHECK(grown_bytes[31] == 7);
    nostd::free(grown);

    void *aligned = allocate(HEAP_ALLOCATOR, 32, 64);
    CHECK(aligned != nullptr);
    CHECK(is_aligned(aligned, 64));
    static_cast<u8 *>(aligned)[0] = 9;
    void *realigned = resize(HEAP_ALLOCATOR, aligned, 32, 128, 64);
    CHECK(realigned != nullptr);
    CHECK(is_aligned(realigned, 64));
    CHECK(static_cast<u8 *>(realigned)[0] == 9);
    free(HEAP_ALLOCATOR, realigned);

    void *zeroed = allocate(24);
    CHECK(zeroed != nullptr);
    CHECK(bytes_are(zeroed, 24, 0));
    nostd::free(zeroed);

    void *raw = allocate_uninitialized(24);
    CHECK(raw != nullptr);
    static_cast<u8 *>(raw)[0]  = 1;
    static_cast<u8 *>(raw)[23] = 2;
    CHECK(static_cast<u8 *>(raw)[0] == 1);
    CHECK(static_cast<u8 *>(raw)[23] == 2);
    nostd::free(raw);

    u32 *values = allocate_array<u32>(4);
    CHECK(values != nullptr);
    CHECK(values[0] == 0);
    CHECK(values[3] == 0);
    values[0] = 1;
    values[3] = 4;
    u32 *resized_values = resize_array(values, 4, 8);
    CHECK(resized_values != nullptr);
    CHECK(resized_values[0] == 1);
    CHECK(resized_values[3] == 4);
    nostd::free(resized_values);

    CHECK(allocate_array<u64>(USIZE_MAX) == nullptr);
    CHECK(allocate_array<u8>(0) == nullptr);
    void *from_null = resize(static_cast<void *>(nullptr), 0, 16);
    CHECK(from_null != nullptr);
    CHECK(bytes_are(from_null, 16, 0));
    nostd::free(from_null);

    void *discard = allocate(8);
    CHECK(resize(discard, 8, 0) == nullptr);

    Counting counting{};
    Allocator counting_allocator{counting_proc, &counting};
    {
        NOSTD_PUSH_ALLOCATOR(counting_allocator);
        CHECK(get_allocator().proc == counting_proc);
        CHECK(get_allocator().data == &counting);
        void *outer = allocate(8);
        CHECK(outer != nullptr);
        {
            NOSTD_PUSH_ALLOCATOR(HEAP_ALLOCATOR);
            CHECK(get_allocator().proc == aligned_allocator_proc);
            void *inner = allocate(16);
            CHECK(inner != nullptr);
            nostd::free(inner);
        }
        CHECK(get_allocator().data == &counting);
        nostd::free(outer);
        free_all();
    }
    CHECK(get_allocator().proc == aligned_allocator_proc);
    CHECK(counting.allocations == 1);
    CHECK(counting.frees == 1);
    CHECK(counting.free_alls == 1);

    set_allocator(counting_allocator);
    CHECK(get_allocator().data == &counting);
    reset_allocator();
    CHECK(get_allocator().proc == aligned_allocator_proc);
}
