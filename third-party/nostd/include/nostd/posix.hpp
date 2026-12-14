#pragma once

#include <nostd/platform.hpp>
#include <nostd/detail/string_view_type.hpp>
#include <nostd/types.hpp>

#if NOSTD_OS_POSIX

#include <pthread.h>

namespace nostd::posix {

using Descriptor  = int;
using File_Handle = Descriptor;

using Thread_Handle               = pthread_t;
using Mutex                       = pthread_mutex_t;
using Read_Write_Mutex            = pthread_rwlock_t;
using Condition_Variable          = pthread_cond_t;
using Mutex_Storage               = Mutex;
using Read_Write_Mutex_Storage    = Read_Write_Mutex;
using Condition_Variable_Storage  = Condition_Variable;

// copy_contents reports DONE when the bytes are in place, FALLBACK when the
// caller should copy them itself, and FAILED when errno is the error.
enum class Copy_Status : u8 {
    DONE,
    FALLBACK,
    FAILED,
};

struct Native_Path {
    char *data = nullptr;
    usize size = 0;
};

// Copies `path` into temporary storage with a trailing NUL.
// `data` stays until rewind or destroy_temporary_storage. to_native_path() does not free it.
[[nodiscard]] NOSTD_API Native_Path to_native_path(String_View path) noexcept;

// A stored handle is the descriptor plus one, because descriptor 0 is valid and stored 0 is closed.
[[nodiscard]] constexpr File_Handle to_file_handle(uptr stored) noexcept {
    return static_cast<File_Handle>(stored) - 1;
}

[[nodiscard]] constexpr uptr to_stored_handle(File_Handle handle) noexcept {
    return static_cast<uptr>(handle) + 1;
}

[[nodiscard]] NOSTD_API u32 get_last_error() noexcept;

} // namespace nostd::posix

#endif
