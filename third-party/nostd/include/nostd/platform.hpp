#pragma once

// libc hides copy_file_range, posix_fadvise, and dirent file types unless a
// feature macro is set before the first libc header. This header is included
// before those headers.
#if defined(__linux__) && !defined(_GNU_SOURCE)
#define _GNU_SOURCE
#endif
#if defined(__APPLE__) && !defined(_DARWIN_C_SOURCE)
#define _DARWIN_C_SOURCE
#endif

#ifdef _WIN32
#define NOSTD_OS_WINDOWS 1
#else
#define NOSTD_OS_WINDOWS 0
#endif

#ifdef __linux__
#define NOSTD_OS_LINUX 1
#else
#define NOSTD_OS_LINUX 0
#endif

#ifdef __APPLE__
#define NOSTD_OS_MACOS 1
#else
#define NOSTD_OS_MACOS 0
#endif

#if NOSTD_OS_LINUX || NOSTD_OS_MACOS
#define NOSTD_OS_POSIX 1
#else
#define NOSTD_OS_POSIX 0
#endif

#ifdef NOSTD_BUILD_SHARED
#ifdef _WIN32
#ifdef NOSTD_BUILDING
#define NOSTD_API __declspec(dllexport)
#else
#define NOSTD_API __declspec(dllimport)
#endif
#elif defined(__GNUC__) || defined(__clang__)
#define NOSTD_API __attribute__((visibility("default")))
#else
#define NOSTD_API
#endif
#else
#define NOSTD_API
#endif

// MSVC: Use the intrinsic which maps to the appropriate inlined assembly
#if defined(_MSC_VER) && (_MSC_VER >= 1300)
#define NOSTD_DEBUG_BREAK() __debugbreak()

// ARM64 on Apple: trap so CI/ctest terminate instead of swallowing SIGINT
#elif defined(__arm64__) && defined(__APPLE__)
#define NOSTD_DEBUG_BREAK() __builtin_debugtrap()

// ARM64 with GCC/Clang: Use brk instruction
#elif defined(__arm64__) && (defined(__GNUC__) || defined(__clang__))
#define NOSTD_DEBUG_BREAK() __asm__("brk 0")

// ARM (32-bit) on Apple: Use trap instruction
#elif defined(__arm__) && defined(__APPLE__)
#define NOSTD_DEBUG_BREAK() __asm__("trap")

// ARM (32-bit) with GCC/Clang: Use bkpt instruction
#elif defined(__arm__) && (defined(__GNUC__) || defined(__clang__))
#define NOSTD_DEBUG_BREAK() __asm__("bkpt 0")

// ARM with Arm Compiler: Use breakpoint intrinsic
#elif defined(__arm__) && defined(__ARMCC_VERSION)
#define NOSTD_DEBUG_BREAK() __breakpoint(0)

// x86/x86_64 with Clang/GCC: Use int3 instruction (AT&T syntax)
#elif (defined(__x86_64__) || defined(__i386__)) && \
    (defined(__GNUC__) || defined(__clang__))
#define NOSTD_DEBUG_BREAK() __asm__("int3")

// x86/x86_64 with MSVC: Use int3 instruction (Intel syntax)
#elif (defined(_M_X64) || defined(_M_IX86)) && defined(_MSC_VER)
#define NOSTD_DEBUG_BREAK() __asm int 3

// PowerPC: Trigger exception via opcode 0x00000000
#elif defined(__powerpc__) || defined(__ppc__) || defined(_ARCH_PPC)
#define NOSTD_DEBUG_BREAK() __asm__(".long 0")

// RISC-V: Use ebreak instruction
#elif defined(__riscv) || defined(__riscv__)
#define NOSTD_DEBUG_BREAK() __asm__("ebreak")

// WebAssembly: No breakpoint support, use unreachable
#elif defined(__wasm__)
#define NOSTD_DEBUG_BREAK() __asm__("unreachable")

// Fallback: Use compiler builtin trap (works on most modern compilers)
#elif defined(__has_builtin) && __has_builtin(__builtin_trap)
#define NOSTD_DEBUG_BREAK() __builtin_trap()

#else
#error nostd has no debug break for this compiler and architecture
#endif

#ifndef NDEBUG
#if defined(_MSC_VER) && !defined(__clang__)
#define NOSTD_UNREACHABLE()  \
    do {                     \
        NOSTD_DEBUG_BREAK(); \
        __assume(false);     \
    } while (false)
#elif defined(__GNUC__) || defined(__clang__)
#define NOSTD_UNREACHABLE()      \
    do {                         \
        NOSTD_DEBUG_BREAK();     \
        __builtin_unreachable(); \
    } while (false)
#else
#define NOSTD_UNREACHABLE()  \
    do {                     \
        NOSTD_DEBUG_BREAK(); \
        for (;;) {           \
        }                    \
    } while (false)
#endif
#else
#if defined(_MSC_VER) && !defined(__clang__)
#define NOSTD_UNREACHABLE() __assume(false)
#elif defined(__GNUC__) || defined(__clang__)
#define NOSTD_UNREACHABLE() __builtin_unreachable()
#else
#define NOSTD_UNREACHABLE() \
    do {                    \
        for (;;) {          \
        }                   \
    } while (false)
#endif
#endif

/// @brief Inserts a CPU pause hint for busy-wait loops.
/// @details No-op on unknown architectures.
///
/// Adapted from SDL3 `SDL_CPUPauseInstruction` (`SDL_atomic.h`).
///
/// Simple DirectMedia Layer
/// Copyright (C) 1997-2026 Sam Lantinga <slouken@libsdl.org>
///
/// This software is provided 'as-is', without any express or implied
/// warranty. In no event will the authors be held liable for any damages
/// arising from the use of this software.
///
/// Permission is granted to anyone to use this software for any purpose,
/// including commercial applications, and to alter it and redistribute it
/// freely, subject to the following restrictions:
///
/// 1. The origin of this software must not be misrepresented; you must not
///    claim that you wrote the original software. If you use this software
///    in a product, an acknowledgment in the product documentation would be
///    appreciated but is not required.
/// 2. Altered source versions must be plainly marked as such, and must not be
///    misrepresented as being the original software.
/// 3. This notice may not be removed or altered from any source distribution.
///
/// Altered: renamed to `NOSTD_PAUSE_CPU`
#if (defined(__GNUC__) || defined(__clang__)) && \
    (defined(__i386__) || defined(__x86_64__)) && !defined(__arm64ec__)
#define NOSTD_PAUSE_CPU() __asm__ __volatile__("pause\n")
#elif (defined(__arm__) && defined(__ARM_ARCH) && __ARM_ARCH >= 7) || \
    defined(__aarch64__)
#define NOSTD_PAUSE_CPU() __asm__ __volatile__("yield" ::: "memory")
#elif defined(__powerpc__) || defined(__powerpc64__)
#define NOSTD_PAUSE_CPU() __asm__ __volatile__("or 27,27,27")
#elif defined(__riscv) && __riscv_xlen == 64
#define NOSTD_PAUSE_CPU() __asm__ __volatile__(".insn i 0x0F, 0, x0, x0, 0x010")
#elif defined(_MSC_VER) && (defined(_M_IX86) || defined(_M_X64))
#include <intrin.h>
#define NOSTD_PAUSE_CPU() _mm_pause()
#elif defined(_MSC_VER) && (defined(_M_ARM) || defined(_M_ARM64))
#define NOSTD_PAUSE_CPU() __yield()
#else
#define NOSTD_PAUSE_CPU()
#endif
