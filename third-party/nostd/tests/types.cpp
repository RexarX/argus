#define NOSTD_TYPES_NO_NAMESPACE
#include <nostd/types.hpp>

static_assert(sizeof(::s8) == sizeof(nostd::s8));
static_assert(sizeof(::s16) == sizeof(nostd::s16));
static_assert(sizeof(::s32) == sizeof(nostd::s32));
static_assert(sizeof(::s64) == sizeof(nostd::s64));
static_assert(sizeof(::u8) == sizeof(nostd::u8));
static_assert(sizeof(::u16) == sizeof(nostd::u16));
static_assert(sizeof(::u32) == sizeof(nostd::u32));
static_assert(sizeof(::u64) == sizeof(nostd::u64));
static_assert(sizeof(::usize) == sizeof(nostd::usize));
static_assert(sizeof(::ssize) == sizeof(nostd::ssize));
static_assert(sizeof(::uptr) == sizeof(nostd::uptr));
static_assert(sizeof(::sptr) == sizeof(nostd::sptr));
static_assert(sizeof(::f32) == sizeof(nostd::f32));
static_assert(sizeof(::f64) == sizeof(nostd::f64));
static_assert(sizeof(::char8) == sizeof(nostd::char8));
static_assert(sizeof(::char16) == sizeof(nostd::char16));
static_assert(sizeof(::char32) == sizeof(nostd::char32));
static_assert(sizeof(::wchar) == sizeof(nostd::wchar));
