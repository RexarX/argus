#include <argus/detail/nostd_types.hpp>
#include <argus/lidar.hpp>

#include <argus/math.hpp>
#include <nostd/assert.hpp>

namespace argus {

void fill_uniform_pattern(f32 fov, f32 vertical_fov, u32 columns, u32 rows,
                          Pattern* pattern) noexcept {
    NOSTD_ASSERT(pattern != nullptr);
    NOSTD_ASSERT(columns > 0);
    NOSTD_ASSERT(rows > 0);
    if (vertical_fov == 0.0F) {
        NOSTD_ASSERT(rows == 1);
    }

    const auto column_count = static_cast<usize>(columns);
    const auto row_count    = static_cast<usize>(rows);
    NOSTD_ASSERT(column_count <= nostd::USIZE_MAX / row_count);
    NOSTD_ASSERT(pattern->directions.size == column_count * row_count);

    const f32 yaw_den   = columns == 1 ? 1.0F : static_cast<f32>(columns - 1);
    const f32 pitch_den = rows == 1 ? 1.0F : static_cast<f32>(rows - 1);

    for (u32 row = 0; row < rows; ++row) {
        const f32 pitch =
            rows == 1 ? 0.0F
                      : (-vertical_fov * 0.5F) +
                            (vertical_fov * static_cast<f32>(row) / pitch_den);
        for (u32 column = 0; column < columns; ++column) {
            const f32 yaw =
                columns == 1 ? 0.0F
                             : (-fov * 0.5F) +
                                   (fov * static_cast<f32>(column) / yaw_den);
            Float3& direction =
                pattern->directions[(static_cast<usize>(row) * column_count) +
                                    column];
            direction = get_direction(yaw, pitch);
        }
    }
}

}
