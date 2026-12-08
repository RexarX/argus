#pragma once

#include <argus/detail/nostd_types.hpp>

#include <argus/error.hpp>

#include <nostd/mem/allocator.hpp>
#include <nostd/string.hpp>
#include <nostd/string_view.hpp>

namespace argus::resource_files {

bool valid_string(nostd::String_View value) noexcept;

Error copy(nostd::String_View value, nostd::Allocator allocator,
           nostd::String* out) noexcept;

Error absolute_path(nostd::String_View path, nostd::Allocator allocator,
                    nostd::String* out) noexcept;

// Resolve an asset relative to the owning JSON file's absolute directory.
Error resolve_asset(nostd::String_View directory, nostd::String_View path,
                    nostd::Allocator allocator, nostd::String* out) noexcept;
// Write a relative path from the destination JSON directory when both paths
// share a filesystem root. The path may cross sibling directories.
Error rebase_asset(nostd::String_View directory, nostd::String_View path,
                   nostd::Allocator allocator, nostd::String* out) noexcept;

Error replace(nostd::String_View path, nostd::String_View contents) noexcept;

}
