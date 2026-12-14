#pragma once

#include <nostd/platform.hpp>
#include <nostd/posix.hpp>
#include <nostd/time.hpp>
#include <nostd/types.hpp>

#if NOSTD_OS_MACOS

struct stat;

namespace nostd::macos {

using posix::Copy_Status;
using posix::Descriptor;
using posix::File_Handle;
using posix::Native_Path;
using posix::Thread_Handle;
using posix::Mutex;
using posix::Read_Write_Mutex;
using posix::Condition_Variable;
using posix::Mutex_Storage;
using posix::Read_Write_Mutex_Storage;
using posix::Condition_Variable_Storage;

// Darwin's user-space semaphore is a Mach port name.
using Semaphore_Handle  = u32;
using Semaphore_Storage = Semaphore_Handle;

using posix::get_last_error;
using posix::to_file_handle;
// `data` stays in temporary storage until rewind or destroy_temporary_storage.
using posix::to_native_path;
using posix::to_stored_handle;

NOSTD_API void advise_sequential(Descriptor fd) noexcept;

[[nodiscard]] NOSTD_API Copy_Status copy_contents(Descriptor from, Descriptor to) noexcept;

[[nodiscard]] NOSTD_API System_Time get_modification_time(const struct stat &status) noexcept;

[[nodiscard]] NOSTD_API bool fill_secure_random(void *data, usize size) noexcept;

} // namespace nostd::macos

#endif
