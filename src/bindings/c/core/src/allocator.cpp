#include <argus/allocator.h>

#include <binding.hpp>

#include <argus/types.h>
#include <argus/allocator.hpp>
#include <argus/error.hpp>

#include <nostd/mem/allocator.hpp>
#include <nostd/mem/common.hpp>

#include <cstddef>
#include <cstdint>

namespace {

void* heap_proc(Argus_Allocator_Mode mode, size_t size, size_t old_size,
                size_t alignment, void* memory, void*) noexcept {
    const auto heap = argus::MIMALLOC_ALLOCATOR;
    return heap.proc(static_cast<nostd::Allocator_Mode>(mode), size, old_size,
                     alignment, memory, heap.data);
}

bool valid_request(Argus_Allocator allocator, size_t alignment,
                   void** out) noexcept {
    return allocator.proc != nullptr && alignment != 0 &&
           (alignment & (alignment - 1)) == 0 && out != nullptr;
}

}

Argus_Allocator argus_get_heap_allocator(void) noexcept {
    return {heap_proc, nullptr};
}

Argus_Status argus_allocator_allocate_uninitialized(Argus_Allocator allocator,
                                                    size_t size,
                                                    size_t alignment,
                                                    void** out) noexcept {
    if (!valid_request(allocator, alignment, out)) {
        return argus::binding::invalid(
            "Invalid allocator, alignment, or output!");
    }
    void* memory = nullptr;
    if (size != 0) {
        memory = allocator.proc(ARGUS_ALLOCATOR_ALLOCATE, size, 0, alignment,
                                nullptr, allocator.data);
        if (memory == nullptr) return argus::binding::out_of_memory();
    }
    *out = memory;
    return ARGUS_OK;
}

Argus_Status argus_allocator_allocate(Argus_Allocator allocator, size_t size,
                                      size_t alignment, void** out) noexcept {
    const auto result =
        argus_allocator_allocate_uninitialized(allocator, size, alignment, out);
    if (result == ARGUS_OK) nostd::fill_memory(*out, 0, size);
    return result;
}

Argus_Status argus_allocator_resize(Argus_Allocator allocator, void* memory,
                                    size_t old_size, size_t new_size,
                                    size_t alignment, void** out) noexcept {
    if (!valid_request(allocator, alignment, out)) {
        return argus::binding::invalid(
            "Invalid allocator, alignment, or output");
    }
    if (memory == nullptr) {
        return argus_allocator_allocate(allocator, new_size, alignment, out);
    }
    if (new_size == 0) {
        const auto result = argus_allocator_free(allocator, memory);
        if (result == ARGUS_OK) *out = nullptr;
        return result;
    }
    void* resized = allocator.proc(ARGUS_ALLOCATOR_RESIZE, new_size, old_size,
                                   alignment, memory, allocator.data);
    if (resized == nullptr) return argus::binding::out_of_memory();
    *out = resized;
    return ARGUS_OK;
}

Argus_Status argus_allocator_free(Argus_Allocator allocator,
                                  void* memory) noexcept {
    if (allocator.proc == nullptr) {
        return argus::binding::invalid("Missing allocator callback!");
    }
    if (memory != nullptr) {
        allocator.proc(ARGUS_ALLOCATOR_FREE, 0, 0,
                       ARGUS_ALLOCATOR_DEFAULT_ALIGNMENT, memory,
                       allocator.data);
    }
    return ARGUS_OK;
}

Argus_Status argus_allocator_free_all(Argus_Allocator allocator) noexcept {
    Argus_Allocator_Caps caps = {};
    const auto result         = argus_allocator_get_caps(allocator, &caps);
    if (result != ARGUS_OK) return result;
    if ((caps & ARGUS_ALLOCATOR_CAP_FREE_ALL) == 0) {
        return argus::binding::status(argus::fail(
            argus::Error::UNSUPPORTED, "Allocator cannot free all blocks!"));
    }
    allocator.proc(ARGUS_ALLOCATOR_FREE_ALL, 0, 0,
                   ARGUS_ALLOCATOR_DEFAULT_ALIGNMENT, nullptr, allocator.data);
    return ARGUS_OK;
}

Argus_Status argus_allocator_get_caps(Argus_Allocator allocator,
                                      Argus_Allocator_Caps* out) noexcept {
    if (allocator.proc == nullptr || out == nullptr) {
        return argus::binding::invalid("Missing allocator callback or output!");
    }
    const auto caps = allocator.proc(ARGUS_ALLOCATOR_GET_CAPS, 0, 0,
                                     ARGUS_ALLOCATOR_DEFAULT_ALIGNMENT, nullptr,
                                     allocator.data);
    *out = static_cast<Argus_Allocator_Caps>(reinterpret_cast<uintptr_t>(caps));
    return ARGUS_OK;
}
