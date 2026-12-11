#include <argus/types.h>

#include <binding.hpp>

#include <argus/error.hpp>
#include <argus/lidar.hpp>

#include <nostd/array.hpp>
#include <nostd/math.hpp>
#include <nostd/string_view.hpp>
#include <nostd/types.hpp>

#include <cstddef>
#include <cstdint>

using namespace argus::binding;

const char* argus_last_error_message(void) noexcept {
    return argus::last_error_message().data;
}

Argus_Status argus_fill_uniform_pattern(float fov, float vertical_fov,
                                        uint32_t columns, uint32_t rows,
                                        Argus_Float3* out,
                                        size_t count) noexcept {
    if (columns == 0 || rows == 0 || (vertical_fov == 0.0f && rows != 1) ||
        !nostd::isfinite(fov) || !nostd::isfinite(vertical_fov) ||
        columns > nostd::USIZE_MAX / rows ||
        static_cast<size_t>(columns) * rows != count || out == nullptr) {
        return invalid("Invalid uniform pattern dimensions or output size!");
    }
    argus::Pattern pattern;
    if (!allocate(&pattern.directions, count)) return out_of_memory();
    argus::fill_uniform_pattern(fov, vertical_fov, columns, rows, &pattern);
    copy_to_c(out, pattern.directions);
    argus::destroy(&pattern);
    return ARGUS_OK;
}
