#include "resource_files.hpp"

#include <argus/allocator.hpp>
#include <argus/detail/nostd_types.hpp>
#include <argus/error.hpp>

#include <nostd/checked.hpp>
#include <nostd/defer.hpp>
#include <nostd/filesystem.hpp>
#include <nostd/format.hpp>
#include <nostd/mem/allocator.hpp>
#include <nostd/mem/temporary_storage.hpp>
#include <nostd/string.hpp>
#include <nostd/string_view.hpp>

namespace argus::resource_files {

bool valid_string(nostd::String_View value) noexcept {
    if (value.size == 0 || value.data == nullptr) return false;
    for (const char unit : value) {
        if (unit == '\0') return false;
    }
    return true;
}

Error copy(nostd::String_View value, nostd::Allocator allocator,
           nostd::String* out) noexcept {
    out->allocator = allocator;
    if (!nostd::try_reserve(out, value.size)) {
        return fail(Error::OUT_OF_MEMORY, "Could not allocate scene string!");
    }

    nostd::append(out, value);
    return Error::NONE;
}

Error absolute_path(nostd::String_View path, nostd::Allocator allocator,
                    nostd::String* out) noexcept {
    if (!valid_string(path)) {
        return fail(Error::INVALID, "Invalid resource file path!");
    }

    // The path resolver rewinds its own temporary storage before returning.
    nostd::String absolute;
    const auto status =
        nostd::get_absolute_path(path, &absolute, get_default_allocator());
    if (status == nostd::File_Error::NONE) nostd::normalize_path(&absolute);
    const auto error =
        status == nostd::File_Error::NONE
            ? copy(absolute, allocator, out)
            : fail(Error::INVALID, "Invalid resource file path!");
    nostd::destroy(&absolute);
    return error;
}

Error resolve_asset(nostd::String_View directory, nostd::String_View path,
                    nostd::Allocator allocator, nostd::String* out) noexcept {
    if (!valid_string(path) || !valid_string(directory) ||
        !nostd::is_absolute_path(directory)) {
        return fail(Error::INVALID, "Invalid asset path or JSON directory!");
    }

    const bool absolute = nostd::is_absolute_path(path);
#ifdef _WIN32
    const bool drive_relative = !absolute && path.size >= 2u && path[1] == ':';
    const bool root_relative =
        nostd::is_path_separator(path[0]) &&
        (path.size == 1u || !nostd::is_path_separator(path[1]));
    if (drive_relative || root_relative) {
        return fail(Error::INVALID,
                    "Asset path requires a fully qualified root!");
    }
#endif
    if (absolute) {
        return absolute_path(path, allocator, out);
    }

    usize capacity = 0;
    out->allocator = allocator;
    if (!nostd::try_add(&capacity, directory.size, path.size) ||
        !nostd::try_add(&capacity, capacity, usize{1}) ||
        !nostd::try_reserve(out, capacity)) {
        return fail(Error::OUT_OF_MEMORY, "Could not allocate asset path!");
    }
    nostd::append(out, directory);
    nostd::append_path(out, path);
    nostd::normalize_path(out);
    return Error::NONE;
}

Error rebase_asset(nostd::String_View directory, nostd::String_View path,
                   nostd::Allocator allocator, nostd::String* out) noexcept {
    if (!valid_string(path) || !valid_string(directory) ||
        !nostd::is_absolute_path(path) || !nostd::is_absolute_path(directory)) {
        return fail(Error::INVALID, "Cannot rebase an unresolved asset path!");
    }

    auto parent   = directory;
    usize parents = 0;
    while (!nostd::begins_with(path, parent) ||
           (path.size != parent.size && parent[parent.size - 1] != '/' &&
            path[parent.size] != '/')) {
        const auto next = nostd::get_parent(parent);
        if (next.size == 0 || next.size == parent.size) {
            return copy(path, allocator, out);
        }
        parent = next;
        ++parents;
    }

    usize start = parent.size;
    if (start < path.size && path[start] == '/') ++start;
    usize capacity = 0;
    out->allocator = allocator;
    if (!nostd::try_multiply(&capacity, parents, usize{3}) ||
        !nostd::try_add(&capacity, capacity, path.size - start) ||
        !nostd::try_reserve(out, capacity)) {
        return fail(Error::OUT_OF_MEMORY,
                    "Could not allocate rebased asset path!");
    }

    for (usize index = 0; index < parents; ++index) {
        nostd::append(out, "../");
    }
    nostd::append(
        out, nostd::create_string_view(path.data + start, path.size - start));
    return Error::NONE;
}

Error replace(nostd::String_View path, nostd::String_View contents) noexcept {
    nostd::String temporary{.allocator = nostd::get_temporary_allocator()};
    defer {
        nostd::destroy(&temporary);
    };
    usize capacity = 0;
    if (!nostd::try_add(&capacity, path.size, usize{32}) ||
        !nostd::try_reserve(&temporary, capacity)) {
        return fail(Error::OUT_OF_MEMORY,
                    "Could not allocate temporary scene path!");
    }

    nostd::File file;
    auto status = nostd::File_Error::ALREADY_EXISTS;
    for (u32 attempt = 0;
         attempt < 256 && status == nostd::File_Error::ALREADY_EXISTS;
         ++attempt) {
        nostd::Format_Text<3> number;
        nostd::format_to(&number, "%", attempt);
        const auto digits = nostd::create_string_view(number.data, number.size);
        nostd::clear(&temporary);
        nostd::append(&temporary, path);
        nostd::append(&temporary, ".argus-");
        nostd::append(&temporary, digits);
        nostd::append(&temporary, ".tmp");
        status =
            nostd::open(&file, temporary, nostd::File_Mode::CREATE_EXCLUSIVE);
    }

    if (status == nostd::File_Error::NONE) {
        status = nostd::write(&file, contents);
        if (status == nostd::File_Error::NONE) {
            status = nostd::sync_to_disk(&file);
        }
        nostd::close(&file);
        if (status == nostd::File_Error::NONE) {
            status = nostd::move_path(temporary, path);
        }
        if (status != nostd::File_Error::NONE) {
            (void)nostd::delete_file(temporary);
        }
    }

    return status == nostd::File_Error::NONE
               ? Error::NONE
               : fail(Error::INVALID, "Could not replace the scene file!");
}

}
