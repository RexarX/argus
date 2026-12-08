#include <nostd/posix.hpp>

#include <nostd/mem/common.hpp>
#include <nostd/mem/temporary_storage.hpp>
#include <nostd/panic.hpp>
#include <nostd/string_view.hpp>

#include <errno.h>

namespace nostd::posix {

Native_Path to_native_path(String_View path) noexcept {
    void *memory = allocate_temporary(path.size + 1);
    if (memory == nullptr) [[unlikely]] {
        NOSTD_PANIC("Temporary allocation failed!");
    }

    char *bytes = static_cast<char *>(memory);
    if (path.size > 0) copy_memory(bytes, path.data, path.size);
    bytes[path.size] = 0;

    Native_Path native{};
    native.data = bytes;
    native.size = path.size;
    return native;
}

u32 get_last_error() noexcept {
    return static_cast<u32>(errno);
}

} // namespace nostd::posix
