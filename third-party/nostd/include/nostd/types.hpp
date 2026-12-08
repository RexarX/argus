#pragma once

namespace nostd {

using s8  = signed char;
using s16 = short;
using s32 = int;
using s64 = long long;

using u8  = unsigned char;
using u16 = unsigned short;
using u32 = unsigned int;
using u64 = unsigned long long;

using usize = decltype(sizeof(0));
using ssize = decltype(static_cast<char*>(nullptr) - static_cast<char*>(nullptr));
using uptr  = usize;
using sptr  = ssize;

using f32 = float;
using f64 = double;

using char8  = char8_t;
using char16 = char16_t;
using char32 = char32_t;
using wchar  = wchar_t;

static_assert(sizeof(s8)  == 1 && sizeof(u8)  == 1);
static_assert(sizeof(s16) == 2 && sizeof(u16) == 2);
static_assert(sizeof(s32) == 4 && sizeof(u32) == 4);
static_assert(sizeof(s64) == 8 && sizeof(u64) == 8);
static_assert(sizeof(uptr) == sizeof(void*) && sizeof(sptr) == sizeof(void*));
static_assert(sizeof(f32) == 4 && sizeof(f64) == 8);

// Over-aligned types can request a larger alignment.
inline constexpr usize MAX_FUNDAMENTAL_ALIGNMENT = []() consteval {
    usize alignment = alignof(long double);
    if (alignment < alignof(s64))    alignment = alignof(s64);
    if (alignment < alignof(void *)) alignment = alignof(void *);
    return alignment;
}();

inline constexpr s8  S8_MAX  = 0x7F;
inline constexpr s8  S8_MIN  = -S8_MAX - 1;
inline constexpr s16 S16_MAX = 0x7FFF;
inline constexpr s16 S16_MIN = -S16_MAX - 1;
inline constexpr s32 S32_MAX = 0x7FFFFFFF;
inline constexpr s32 S32_MIN = -S32_MAX - 1;
inline constexpr s64 S64_MAX = 0x7FFFFFFFFFFFFFFFll;
inline constexpr s64 S64_MIN = -S64_MAX - 1;

inline constexpr u8  U8_MAX  = static_cast<u8>(~u8{0});
inline constexpr u16 U16_MAX = static_cast<u16>(~u16{0});
inline constexpr u32 U32_MAX = ~u32{0};
inline constexpr u64 U64_MAX = ~u64{0};

inline constexpr usize USIZE_MAX = ~usize{0};
inline constexpr uptr  UPTR_MAX  = ~uptr{0};
inline constexpr ssize SSIZE_MAX = static_cast<ssize>(USIZE_MAX >> 1);
inline constexpr ssize SSIZE_MIN = -SSIZE_MAX - 1;

// IEEE 754 limits and quiet NaNs.
inline constexpr f32 F32_MIN        = 0x1p-126f;
inline constexpr f32 F32_MAX        = 0x1.fffffeP+127f;
inline constexpr f32 F32_EPSILON    = 0x1p-23f;
inline constexpr f32 F32_NAN        = __builtin_bit_cast(f32, 0x7FC00000u);
inline constexpr f64 F64_MIN        = 0x1p-1022;
inline constexpr f64 F64_MAX        = 0x1.fffffffffffffP+1023;
inline constexpr f64 F64_EPSILON    = 0x1p-52;
inline constexpr f64 F64_NAN        = __builtin_bit_cast(f64, 0x7FF8000000000000ull);
inline constexpr f64 F64_TWO_POW_64 = 0x1p64;

inline constexpr char8  CHAR8_MAX  = static_cast<char8>(~char8{0});
inline constexpr char16 CHAR16_MAX = static_cast<char16>(~char16{0});
inline constexpr char32 CHAR32_MAX = static_cast<char32>(~char32{0});
inline constexpr char   CHAR_MAX   = static_cast<char>(static_cast<char>(-1) < char{0} ? 0x7F : 0xFF);
inline constexpr char   CHAR_MIN   = static_cast<char>(static_cast<char>(-1) < char{0} ? -0x80 : 0);

}

// Define before including this header to also expose the aliases globally.
#ifdef NOSTD_TYPES_NO_NAMESPACE
using nostd::s8;
using nostd::s16;
using nostd::s32;
using nostd::s64;
using nostd::u8;
using nostd::u16;
using nostd::u32;
using nostd::u64;
using nostd::usize;
using nostd::ssize;
using nostd::uptr;
using nostd::sptr;
using nostd::f32;
using nostd::f64;
using nostd::char8;
using nostd::char16;
using nostd::char32;
using nostd::wchar;
#endif
