#include <nostd/mem/aligned_alloc.hpp>
#include <nostd/mem/temporary_storage.hpp>
#include <nostd/print.hpp>

#include "check.hpp"

using namespace nostd;

namespace {

struct Print_Count {
    usize allocations = 0;
    usize frees       = 0;
};

void *counting_heap_proc(
        Allocator_Mode mode,
        usize size,
        usize old_size,
        usize alignment,
        void *old_memory,
        void *data) noexcept {
    auto *counting = static_cast<Print_Count *>(data);
    if (mode == Allocator_Mode::ALLOCATE) counting->allocations += 1;
    if (mode == Allocator_Mode::FREE) counting->frees += 1;
    return aligned_allocator_proc(mode, size, old_size, alignment, old_memory, nullptr);
}

} // namespace

void test_print() {
    print("%\n", 1);
    println("Hello there!");

    print(String_View{"view "});
    Static_String<8> fixed{};
    append(&fixed, "static");
    println(fixed);

    String owned = create_string("owned");
    println(owned);
    destroy(&owned);

    Static_Array<int, 2> numbers{};
    append(&numbers, 1);
    append(&numbers, 2);
    println(numbers);

    const int slice_values[] = {1, 2};
    println(create_slice(slice_values, 2));

    if (has_temporary_storage()) destroy_temporary_storage();
    print("%", 3);
    CHECK(!has_temporary_storage());

    constexpr usize length = PRINT_BUFFER_CAPACITY + 32;
    char long_text[length + 1];
    for (usize index = 0; index < length; index += 1) {
        long_text[index] = 'b';
    }
    long_text[length] = '\0';

    print("%", long_text);
    CHECK(has_temporary_storage());
    CHECK(get_used_bytes(*get_temporary_storage()) == 0);
    destroy_temporary_storage();

    Print_Count count{};
    Allocator allocator{};
    allocator.proc = counting_heap_proc;
    allocator.data = &count;
    print(allocator, "%", 5);
    println(allocator, "%", 6);
    print(STDERR, allocator, "%", 7);
    print(STDOUT, "%", 8);
    CHECK(count.allocations >= 1);
    CHECK(count.frees >= 1);
    CHECK(!has_temporary_storage());

    print(allocator, "%", long_text);
    CHECK(!has_temporary_storage());
    CHECK(count.allocations >= 2);
    CHECK(count.frees >= 2);
}
