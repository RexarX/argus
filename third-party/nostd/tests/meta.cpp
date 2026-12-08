#include <nostd/meta.hpp>

#include "check.hpp"

using namespace nostd;

enum class Sample : u8 {
    RED,
};

enum Plain : s32 {
    PLAIN = -1,
};

enum Plain_Unsigned : u32 {
    PLAIN_UNSIGNED = 0,
};

struct Integer_Like {
    s32 value;

    constexpr Integer_Like(f64 number) noexcept : value(static_cast<s32>(number)) {}
    constexpr Integer_Like(s32 number) noexcept : value(number) {}

    friend constexpr bool operator==(Integer_Like left, Integer_Like right) noexcept {
        return left.value == right.value;
    }

    friend constexpr bool operator<(Integer_Like left, Integer_Like right) noexcept {
        return left.value < right.value;
    }

    friend constexpr bool operator>(Integer_Like left, Integer_Like right) noexcept {
        return left.value > right.value;
    }
};

struct Incomplete;

struct Meta_Point {
    s32 x;
    s32 y;
};

union Meta_Bits {
    s32 signed_value;
    u32 unsigned_value;
};

class Meta_Class {
public:
    s32 value;
};

struct Copy_Hook {
    Copy_Hook(const Copy_Hook &) noexcept {}
};

struct Bare {
    s32 value;
};

struct Equal_Only {
    s32 value;
};

constexpr bool operator==(const Equal_Only &, const Equal_Only &) noexcept {
    return true;
}

constexpr bool meta_works() noexcept {
    if (!Is_Same<Identity<s32>, s32>) return false;
    if (Is_Same<Identity<s32>, s64>) return false;

    if (!Is_Same<Remove_Reference<s32 &>::Type, s32>) return false;
    if (!Is_Same<Remove_Reference<s32 &&>::Type, s32>) return false;
    if (!Is_Same<Remove_Reference<s32>::Type, s32>) return false;
    if (!Is_Same<Remove_Reference_Type<s32 &>, s32>) return false;
    if (!Is_Same<Remove_Reference_Type<s32 &&>, s32>) return false;

    if (!Is_Same<Remove_Const<const s32>::Type, s32>) return false;
    if (!Is_Same<Remove_Const<s32>::Type, s32>) return false;
    if (!Is_Same<Remove_Const_Type<const s32>, s32>) return false;

    if (!Is_Same<Remove_Volatile<volatile s32>::Type, s32>) return false;
    if (!Is_Same<Remove_Volatile<s32>::Type, s32>) return false;
    if (!Is_Same<Remove_Volatile_Type<volatile s32>, s32>) return false;

    if (!Is_Same<Remove_CV<const volatile s32>::Type, s32>) return false;
    if (!Is_Same<Remove_CV<const s32>::Type, s32>) return false;
    if (!Is_Same<Remove_CV_Type<const volatile s32>, s32>) return false;
    if (!Is_Same<Remove_CVRef_Type<const s32 &>, s32>) return false;
    if (!Is_Same<Remove_CVRef_Type<volatile s32 &&>, s32>) return false;

    if (!Is_Same<Remove_Pointer<s32 *>::Type, s32>) return false;
    if (!Is_Same<Remove_Pointer_Type<s32 *>, s32>) return false;
    if (!Is_Same<Remove_Pointer<const s32 *>::Type, const s32>) return false;
    if (!Is_Same<Remove_Pointer<s32 *const>::Type, s32>) return false;
    if (!Is_Same<Remove_Pointer<s32 *volatile>::Type, s32>) return false;
    if (!Is_Same<Remove_Pointer<s32 *const volatile>::Type, s32>) return false;
    if (!Is_Same<Remove_Pointer<s32>::Type, s32>) return false;

    if (!Is_Same<s32, s32>) return false;
    if (Is_Same<s32, s64>) return false;

    if (!Is_Const<const s32>) return false;
    if (Is_Const<s32>) return false;
    if (!Is_Const<s32 *const>) return false;
    if (Is_Const<const s32 *>) return false;

    if (!Is_Reference<s32 &>) return false;
    if (!Is_Reference<s32 &&>) return false;
    if (Is_Reference<s32>) return false;

    if (!Is_Pointer<s32 *>) return false;
    if (!Is_Pointer<Sample *>) return false;
    if (Is_Pointer<s32>) return false;
    if (Is_Pointer<Sample>) return false;

    if (!Is_Enum<Sample>) return false;
    if (!Is_Enum<const Sample>) return false;
    if (!Is_Enum<Sample &>) return false;
    if (Is_Enum<s32>) return false;
    if (Is_Enum<Sample *>) return false;

    if (!Is_Struct<Meta_Point>) return false;
    if (!Is_Struct<const Meta_Point>) return false;
    if (!Is_Struct<Meta_Point &>) return false;
    if (!Is_Struct<Meta_Class>) return false;
    if (Is_Struct<Meta_Point *>) return false;
    if (Is_Struct<Sample>) return false;
    if (Is_Struct<s32>) return false;
    if (Is_Struct<Meta_Bits>) return false;
    if (!Is_Union<Meta_Bits>) return false;
    if (!Is_Union<const Meta_Bits>) return false;
    if (!Is_Union<Meta_Bits &>) return false;
    if (Is_Union<Meta_Bits *>) return false;
    if (Is_Union<Meta_Point>) return false;
    if (Is_Union<s32>) return false;
    if (Is_Union<Sample>) return false;

    if (!Is_Bool<bool>) return false;
    if (!Is_Bool<const bool>) return false;
    if (!Is_Bool<bool &>) return false;
    if (Is_Bool<s32>) return false;
    if (Is_Bool<char>) return false;
    if (Is_Bool<bool *>) return false;

    if (!Is_Character<char>) return false;
    if (!Is_Character<const char>) return false;
    if (!Is_Character<char &>) return false;
    if (!Is_Character<const char &>) return false;
    if (!Is_Character<char8>) return false;
    if (!Is_Character<char16>) return false;
    if (!Is_Character<char32>) return false;
    if (!Is_Character<wchar>) return false;
    if (Is_Character<s8>) return false;
    if (Is_Character<bool>) return false;
    if (Is_Character<char *>) return false;
    if (Is_Character<const char *>) return false;

    if (!Is_Floating<f32>) return false;
    if (!Is_Floating<const f32>) return false;
    if (!Is_Floating<f64 &>) return false;
    if (Is_Floating<s32>) return false;
    if (Is_Floating<f32 *>) return false;

    if (!Is_Signed_Integer<s32>) return false;
    if (!Is_Signed_Integer<const s32>) return false;
    if (!Is_Signed_Integer<s32 &>) return false;
    if (!Is_Signed_Integer<s8>) return false;
    if (!Is_Signed_Integer<ssize>) return false;
    if (Is_Signed_Integer<bool>) return false;
    if (Is_Signed_Integer<char>) return false;
    if (Is_Signed_Integer<const char>) return false;
    if (Is_Signed_Integer<u32>) return false;
    if (Is_Signed_Integer<f64>) return false;
    if (Is_Signed_Integer<Sample>) return false;
    if (Is_Signed_Integer<s32 *>) return false;

    if (!Is_Unsigned_Integer<u32>) return false;
    if (!Is_Unsigned_Integer<const u32>) return false;
    if (!Is_Unsigned_Integer<usize>) return false;
    if (Is_Unsigned_Integer<s32>) return false;
    if (Is_Unsigned_Integer<bool>) return false;
    if (Is_Unsigned_Integer<char>) return false;
    if (Is_Unsigned_Integer<f32>) return false;

    if (!Is_Signed_Integer<long>) return false;
    if (!Is_Signed_Integer<const volatile long &>) return false;
    if (!Is_Signed_Integer<volatile s64>) return false;
    if (!Is_Signed_Integer<short>) return false;
    if (Is_Signed_Integer<unsigned long>) return false;
    if (Is_Signed_Integer<Integer_Like>) return false;
    if (Is_Signed_Integer<Plain>) return false;
    if (Is_Signed_Integer<Incomplete>) return false;
    if (Is_Signed_Integer<long double>) return false;

    if (!Is_Unsigned_Integer<unsigned long>) return false;
    if (!Is_Unsigned_Integer<const unsigned long &>) return false;
    if (!Is_Unsigned_Integer<unsigned short>) return false;
    if (!Is_Unsigned_Integer<u8>) return false;
    if (!Is_Unsigned_Integer<const volatile u16 &>) return false;
    if (Is_Unsigned_Integer<long>) return false;
    if (Is_Unsigned_Integer<Integer_Like>) return false;
    if (Is_Unsigned_Integer<Plain_Unsigned>) return false;
    if (Is_Unsigned_Integer<Incomplete>) return false;

    if (!(Integer_Like(1.5) == Integer_Like(1))) return false;
    if (!(Integer_Like(-1) < Integer_Like(0))) return false;
    if (!(Integer_Like(0) > Integer_Like(-1))) return false;

    if (!Is_Trivially_Copyable<s32>) return false;
    if (!Is_Trivially_Copyable<const s32>) return false;
    if (!Is_Trivially_Copyable<volatile s32>) return false;
    if (!Is_Trivially_Copyable<const s32 *>) return false;
    if (Is_Trivially_Copyable<s32 &>) return false;
    if (Is_Trivially_Copyable<Copy_Hook>) return false;
    if (Is_Trivially_Copyable<const Copy_Hook>) return false;

    if (!Is_Integer<s32>) return false;
    if (!Is_Integer<const s32>) return false;
    if (!Is_Integer<s32 &>) return false;
    if (!Is_Integer<u64>) return false;
    if (!Is_Integer<long>) return false;
    if (!Is_Integer<unsigned long>) return false;
    if (Is_Integer<f64>) return false;
    if (Is_Integer<long double>) return false;
    if (Is_Integer<bool>) return false;
    if (Is_Integer<char>) return false;
    if (Is_Integer<wchar>) return false;
    if (Is_Integer<char8>) return false;
    if (Is_Integer<char16>) return false;
    if (Is_Integer<char32>) return false;
    if (Is_Integer<const char *>) return false;
    if (Is_Integer<s32[4]>) return false;
    if (Is_Integer<void>) return false;
    if (Is_Integer<decltype(nullptr)>) return false;
    if (Is_Integer<Sample>) return false;
    if (Is_Integer<Plain>) return false;
    if (Is_Integer<Integer_Like>) return false;
    if (Is_Integer<Incomplete>) return false;

    if (!Is_Equal_Comparable<s32>) return false;
    if (!Is_Equal_Comparable<const s32 &, s32>) return false;
    if (!Is_Equal_Comparable<s32, u32>) return false;
    if (!Is_Equal_Comparable<s32 *>) return false;
    if (!Is_Not_Equal_Comparable<s32>) return false;
    if (!Is_Less_Comparable<s32>) return false;
    if (!Is_Less_Equal_Comparable<s32>) return false;
    if (!Is_Greater_Comparable<const s32>) return false;
    if (!Is_Greater_Equal_Comparable<s32 &>) return false;
    if (!Is_Equal_Comparable<Sample>) return false;
    if (!Is_Not_Equal_Comparable<Sample>) return false;
    if (Is_Equal_Comparable<Sample, s32>) return false;
    if (!Is_Equal_Comparable<Equal_Only>) return false;
    if (!Is_Not_Equal_Comparable<Equal_Only>) return false;
    if (Is_Less_Comparable<Equal_Only>) return false;
    if (Is_Greater_Comparable<Equal_Only>) return false;
    if (Is_Less_Equal_Comparable<Equal_Only>) return false;
    if (Is_Greater_Equal_Comparable<Equal_Only>) return false;
    if (Is_Equal_Comparable<Bare>) return false;
    if (Is_Not_Equal_Comparable<Bare>) return false;
    if (Is_Less_Comparable<Bare>) return false;

    if (!Is_Same<Make_Index_Sequence<0>, Index_Sequence<>>) return false;
    if (!Is_Same<Make_Index_Sequence<3>, Index_Sequence<0, 1, 2>>) return false;

    if (!Is_Default_Constructible<s32>) return false;
    if (!Is_Default_Constructible<const s32>) return false;
    if (Is_Default_Constructible<s32 &>) return false;
    if (Is_Default_Constructible<void>) return false;
    if (!Is_Trivial_Value<s32>) return false;
    if (!Is_Trivial_Value<char>) return false;
    if (Is_Trivial_Value<const s32>) return false;
    if (Is_Trivial_Value<s32 &>) return false;
    if (Is_Trivial_Value<Copy_Hook>) return false;
    return true;
}

void test_meta() {
    constexpr bool constant_evaluation_is_detected = is_comptime_evaluated();
    CHECK(meta_works());
    CHECK(constant_evaluation_is_detected);
    CHECK(!is_comptime_evaluated());
}
