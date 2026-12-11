#ifndef ARGUS_ALLOCATOR_H
#define ARGUS_ALLOCATOR_H

#include <argus/platform.h>
#include <argus/types.h>

#include <stddef.h>
#include <stdint.h>

ARGUS_C_BEGIN

/// @brief Operation passed to an allocator callback.
typedef uint8_t Argus_Allocator_Mode;
enum {
    ARGUS_ALLOCATOR_ALLOCATE,
    ARGUS_ALLOCATOR_RESIZE,
    ARGUS_ALLOCATOR_FREE,
    ARGUS_ALLOCATOR_FREE_ALL,
    ARGUS_ALLOCATOR_GET_CAPS
};

/// @brief Allocator capability flags.
typedef uint32_t Argus_Allocator_Caps;
enum {
    ARGUS_ALLOCATOR_CAP_NONE             = 0,
    ARGUS_ALLOCATOR_CAP_FREE             = 1u << 0,
    ARGUS_ALLOCATOR_CAP_FREE_ALL         = 1u << 1,
    ARGUS_ALLOCATOR_CAP_RESIZE_IN_PLACE  = 1u << 2,
    ARGUS_ALLOCATOR_CAP_MULTIPLE_THREADS = 1u << 3,
    ARGUS_ALLOCATOR_DEFAULT_ALIGNMENT    = 16
};

/// @brief Allocates or resizes untyped memory, returning NULL on failure.
/// @details Resize preserves the smaller of the old and new sizes and must
/// leave the original block valid on failure. GET_CAPS returns flags encoded
/// as (void*)(uintptr_t)flags. FREE and FREE_ALL return NULL.
typedef void* (*Argus_Allocator_Proc)(Argus_Allocator_Mode mode, size_t size,
                                      size_t old_size, size_t alignment,
                                      void* memory, void* data)ARGUS_C_NOEXCEPT;

/// @brief Caller-owned callback and context. Keep both valid until all
/// blocks are released. Use the same allocator to release each block.
typedef struct Argus_Allocator {
    Argus_Allocator_Proc proc;
    void* data;
} Argus_Allocator;

/// @brief Returns the configured heap allocator. Supports individual frees
/// and concurrent use.
ARGUS_BINDINGS_API Argus_Allocator argus_get_heap_allocator(void)
    ARGUS_C_NOEXCEPT;

/// @brief Allocates uninitialized memory with power-of-two alignment.
/// @details Zero size writes NULL and succeeds. Failure leaves out unchanged.
ARGUS_BINDINGS_API Argus_Status argus_allocator_allocate_uninitialized(
    Argus_Allocator allocator, size_t size, size_t alignment,
    void** out) ARGUS_C_NOEXCEPT;

/// @brief Like argus_allocator_allocate_uninitialized, with zeroed memory.
ARGUS_BINDINGS_API Argus_Status
argus_allocator_allocate(Argus_Allocator allocator, size_t size,
                         size_t alignment, void** out) ARGUS_C_NOEXCEPT;

/// @brief Resizes a block. NULL memory allocates zeroed memory. A new size
/// of zero frees the block and writes NULL. Failure leaves out unchanged.
/// Growth follows the allocator callback's initialization behavior.
ARGUS_BINDINGS_API Argus_Status argus_allocator_resize(
    Argus_Allocator allocator, void* memory, size_t old_size, size_t new_size,
    size_t alignment, void** out) ARGUS_C_NOEXCEPT;

/// @brief Releases a block if supported. NULL memory is a no-op.
ARGUS_BINDINGS_API Argus_Status
argus_allocator_free(Argus_Allocator allocator, void* memory) ARGUS_C_NOEXCEPT;

/// @brief Releases all blocks. Requires ARGUS_ALLOCATOR_CAP_FREE_ALL.
ARGUS_BINDINGS_API Argus_Status
argus_allocator_free_all(Argus_Allocator allocator) ARGUS_C_NOEXCEPT;

/// @brief Writes the allocator's capability flags.
ARGUS_BINDINGS_API Argus_Status argus_allocator_get_caps(
    Argus_Allocator allocator, Argus_Allocator_Caps* out) ARGUS_C_NOEXCEPT;

ARGUS_C_END

#endif
