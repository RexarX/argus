#pragma once

#ifdef __has_builtin
#define NOSTD_HAS_BUILTIN(x) __has_builtin(x)
#else
#define NOSTD_HAS_BUILTIN(x) 0
#endif

// Clang, GCC, and MSVC evaluate `new` / `delete` during constant evaluation.
// MSVC 19.51 still rejects a consteval function that returns or frees that
// allocation (C7595), and it rejects `new T[n]()`. The allocation helpers avoid
// both, so the feature is available here too.
#if defined(__clang__) || defined(__GNUC__) || defined(_MSC_VER)
#define NOSTD_HAS_CONSTEXPR_ALLOCATION 1
#else
#define NOSTD_HAS_CONSTEXPR_ALLOCATION 0
#endif

// constexpr on MSVC. A consteval function that returns or frees a constexpr
// allocation is not a constant expression there.
#if defined(_MSC_VER) && !defined(__clang__)
#define NOSTD_CONSTEVAL constexpr
#else
#define NOSTD_CONSTEVAL consteval
#endif

#if defined(__GNUC__) || defined(__clang__)
#define NOSTD_EXPECT_TRUE(x) __builtin_expect(!!(x), 1)
#define NOSTD_EXPECT_FALSE(x) __builtin_expect(!!(x), 0)
#else
#define NOSTD_EXPECT_TRUE(x) (x)
#define NOSTD_EXPECT_FALSE(x) (x)
#endif

#ifdef _MSC_VER
#define NOSTD_FORCE_INLINE __forceinline
#elif defined(__GNUC__) || defined(__clang__)
#define NOSTD_FORCE_INLINE __attribute__((always_inline)) inline
#else
#define NOSTD_FORCE_INLINE inline
#endif

#if defined(__clang__) || defined(__GNUC__)
// After a lambda parameter list, the GNU attribute applies to the call operator.
// [[gnu::always_inline]] in that position is a type attribute and is ignored.
#define NOSTD_ALWAYS_INLINE __attribute__((always_inline))
#elif defined(_MSC_VER)
#define NOSTD_ALWAYS_INLINE [[msvc::forceinline]]
#else
#define NOSTD_ALWAYS_INLINE
#endif

#ifdef _MSC_VER
#define NOSTD_NO_INLINE __declspec(noinline)
#elif defined(__GNUC__) || defined(__clang__)
#define NOSTD_NO_INLINE __attribute__((noinline))
#else
#define NOSTD_NO_INLINE
#endif
