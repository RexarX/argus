#include <nostd/atomic.hpp>

#include "check.hpp"

using namespace nostd;

namespace {

void atomic_test_function() {}

} // namespace

void test_atomic() {
    u8 byte = 1;
    CHECK(atomic_add(&byte, u8{4}) == 1);
    CHECK(byte == 5);
    CHECK(atomic_sub(&byte, u8{2}) == 5);
    CHECK(byte == 3);
    CHECK(atomic_exchange(&byte, u8{9}) == 3);
    CHECK(byte == 9);

    u8 expected = 9;
    CHECK(atomic_compare_exchange(&byte, &expected, u8{4}));
    CHECK(byte == 4);
    expected = 1;
    CHECK(!atomic_compare_exchange(&byte, &expected, u8{7}));
    CHECK(expected == 4);
    CHECK(byte == 4);

    byte = 0xF0;
    CHECK(atomic_and(&byte, u8{0x3C}) == 0xF0);
    CHECK(byte == 0x30);
    CHECK(atomic_or(&byte, u8{0x01}) == 0x30);
    CHECK(byte == 0x31);
    CHECK(atomic_xor(&byte, u8{0x01}) == 0x31);
    CHECK(byte == 0x30);
    CHECK(atomic_load(&byte, Memory_Order::RELAXED) == 0x30);
    atomic_store(&byte, u8{8}, Memory_Order::RELEASE);
    CHECK(atomic_load(&byte, Memory_Order::ACQUIRE) == 8);

    u32 word = 10;
    CHECK(atomic_add(&word, 1u, Memory_Order::RELAXED) == 10);
    CHECK(word == 11);
    u32 word_expected = 11;
    CHECK(atomic_compare_exchange_weak(&word, &word_expected, 15u));
    CHECK(word == 15);

    alignas(8) u64 wide = 100;
    CHECK(atomic_sub(&wide, 40ull) == 100);
    CHECK(wide == 60);
    atomic_store(&wide, 0xF000000000ull, Memory_Order::RELEASE);
    CHECK(atomic_load(&wide, Memory_Order::ACQUIRE) == 0xF000000000ull);
    CHECK(atomic_exchange(&wide, 0x3000000000ull) == 0xF000000000ull);
    CHECK(atomic_or(&wide, 0xC000000000ull) == 0x3000000000ull);
    CHECK(atomic_and(&wide, 0x7000000000ull) == 0xF000000000ull);
    CHECK(atomic_xor(&wide, 0x3000000000ull) == 0x7000000000ull);
    CHECK(wide == 0x4000000000ull);

    alignas(8) s64 negative = -5;
    CHECK(atomic_add(&negative, 2ll) == -5);
    CHECK(negative == -3);

    bool flag = false;
    CHECK(atomic_exchange(&flag, true) == false);
    CHECK(flag);
    bool flag_expected = false;
    CHECK(!atomic_compare_exchange(&flag, &flag_expected, false));
    CHECK(flag_expected);
    CHECK(atomic_compare_exchange(&flag, &flag_expected, false));
    CHECK(!flag);
    atomic_store(&flag, true);
    CHECK(atomic_load(&flag));

    f32 number = 1.5f;
    CHECK(atomic_add(&number, 0.5f) == 1.5f);
    CHECK(number == 2.0f);
    CHECK(atomic_sub(&number, 0.5f) == 2.0f);
    CHECK(number == 1.5f);
    f32 number_expected = 1.5f;
    CHECK(atomic_compare_exchange(&number, &number_expected, 3.0f));
    CHECK(number == 3.0f);
    CHECK(atomic_exchange(&number, 4.0f) == 3.0f);
    CHECK(atomic_load(&number) == 4.0f);

    alignas(8) f64 precise = 1.5;
    CHECK(atomic_add(&precise, 2.5) == 1.5);
    CHECK(precise == 4.0);
    CHECK(atomic_sub(&precise, 1.0) == 4.0);
    CHECK(precise == 3.0);

    int values[4]{};
    int *pointer = nullptr;
    CHECK(atomic_load(&pointer) == nullptr);
    atomic_store(&pointer, &values[0], Memory_Order::RELEASE);
    CHECK(atomic_load(&pointer, Memory_Order::ACQUIRE) == &values[0]);
    CHECK(atomic_add(&pointer, 2) == &values[0]);
    CHECK(atomic_sub(&pointer, 1) == &values[2]);
    CHECK(atomic_exchange(&pointer, &values[3]) == &values[1]);
    int *pointer_expected = &values[0];
    CHECK(!atomic_compare_exchange(&pointer, &pointer_expected, nullptr));
    CHECK(pointer_expected == &values[3]);
    CHECK(atomic_compare_exchange(&pointer, &pointer_expected, nullptr));
    CHECK(atomic_load(&pointer) == nullptr);
    pointer_expected = &values[0];
    CHECK(!atomic_compare_exchange_weak(&pointer, &pointer_expected, &values[1]));
    CHECK(pointer_expected == nullptr);
    while (!atomic_compare_exchange_weak(&pointer, &pointer_expected, &values[1])) {
        CHECK(pointer_expected == nullptr);
    }
    CHECK(atomic_load(&pointer) == &values[1]);

    const int *const_pointer = &values[0];
    atomic_store(&const_pointer, &values[1]);
    CHECK(atomic_load(&const_pointer) == &values[1]);
    void *void_pointer = &values[0];
    CHECK(atomic_exchange(&void_pointer, nullptr) == &values[0]);

    using Function = void (*)();
    // Empty functions can share an address after linker folding.
    Function function = atomic_test_function;
    CHECK(atomic_exchange(&function, nullptr) == atomic_test_function);
    CHECK(atomic_exchange(&function, atomic_test_function) == nullptr);
    Function function_expected = nullptr;
    CHECK(!atomic_compare_exchange(&function, &function_expected, nullptr));
    CHECK(function_expected == atomic_test_function);
    CHECK(atomic_compare_exchange(&function, &function_expected, nullptr));
    CHECK(atomic_load(&function) == nullptr);

}
