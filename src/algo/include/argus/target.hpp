#pragma once

#include <argus/detail/nostd_types.hpp>

#include <argus/platform.h>
#include <argus/bound.hpp>
#include <argus/error.hpp>
#include <argus/lidar.hpp>
#include <argus/mirror.hpp>

#include <nostd/slice.hpp>
#include <nostd/string_view.hpp>

namespace argus {

/// @brief Scalar written by one `Target`.
/// @details `X`, `Y`, and `Z` are the position components. YAW rotates about
/// world +Y, pitch rises toward +Y, and roll twists around the forward axis.
/// YAW 0 and pitch 0 is forward +Z. ROLL 0 keeps a lidar's up axis at world
/// +Y, and a mirror's width axis at world +X, when the forward axis is +Z.
/// Angles are radians. PITCH near +- π/2 is singular; keep pitch bounds inside
/// that open range. `SCALE` is the lidar pattern scale. `RANGE` is the
/// maximum path length. `WIDTH` and `HEIGHT` are the mirror extents.
enum class Variable : u8 {
    X,
    Y,
    Z,
    YAW,
    PITCH,
    ROLL,
    SCALE,
    RANGE,
    WIDTH,
    HEIGHT,
};

[[nodiscard]] constexpr nostd::String_View to_string(
    Variable variable) noexcept {
    switch (variable) {
        using enum Variable;
        case X:
            return "X";
        case Y:
            return "Y";
        case Z:
            return "Z";
        case YAW:
            return "YAW";
        case PITCH:
            return "PITCH";
        case ROLL:
            return "ROLL";
        case SCALE:
            return "SCALE";
        case RANGE:
            return "RANGE";
        case WIDTH:
            return "WIDTH";
        case HEIGHT:
            return "HEIGHT";
    }
    return "Unknown";
}

/// @brief Which object span a `Target` indexes.
enum class Subject : u8 { LIDAR, MIRROR };

/// @brief One dimension of the flat parameter vector.
/// @details `params[i]` belongs to `targets[i]`. A field with no record stays
/// at its current value. `bounded == false` ignores `min` and `max`; `apply`
/// still writes the value. `subject` selects the lidar or mirror span, and
/// `index` is the element in that span. Orientation is yaw, pitch, and roll
/// stored on the object, so the frame is not decomposed on each write.
/// `SCALE` and `RANGE` belong to a lidar. `WIDTH` and `HEIGHT` belong to a
/// mirror.
///
/// @code
/// Target limits[] = {
///     {.min = 0.0F, .max = 4.0F, .index = 0, .subject = Subject::LIDAR,
///      .variable = Variable::X, .bounded = true},
///     {.index = 0, .subject = Subject::MIRROR, .variable = Variable::YAW},
/// };
/// @endcode
struct Target {
    f32 min           = 0.0F;
    f32 max           = 0.0F;
    u32 index         = 0;
    Subject subject   = Subject::LIDAR;
    Variable variable = Variable::X;
    bool bounded      = false;
};

[[nodiscard]] constexpr bool operator==(const Target& a,
                                        const Target& b) noexcept {
    return a.min == b.min && a.max == b.max && a.index == b.index &&
           a.subject == b.subject && a.variable == b.variable &&
           a.bounded == b.bounded;
}

/// @brief Checks that `targets` can drive `lidars` and `mirrors`.
/// @details Rejects unknown subjects or variables, mismatched variables,
/// out-of-range indices, and duplicate fields. Bounded targets require finite
/// ordered endpoints, pitch strictly inside (-pi/2, pi/2), and positive
/// minima for scale, range, width, and height.
/// @param targets Parameterization, one record per dimension
/// @param lidars Lidars the records may index
/// @param mirrors Mirrors the records may index
/// @return Nothing, or `Error::INVALID` when a record is unusable
[[nodiscard]] ARGUS_API auto validate(
    nostd::Slice<const Target> targets, nostd::Slice<const Lidar> lidars,
    nostd::Slice<const Mirror> mirrors) noexcept -> Result<void>;

/// @brief Copies each bounded target range into `bounds`.
/// @param targets Parameterization, one record per dimension
/// @param bounds Output ranges, one per target
/// @warning Asserts in next cases:
/// - If the spans differ in size.
/// - If a target is not bounded.
/// - If a bounded target has `min > max`.
ARGUS_API void copy_bounds(nostd::Slice<const Target> targets,
                           nostd::Slice<Bound> bounds) noexcept;

/// @brief Reads the current lidar and mirror values selected by `targets`.
/// @param targets Parameterization, one record per dimension
/// @param lidars Lidars the records index
/// @param mirrors Mirrors the records index
/// @param params Output values, one per target
/// @warning Asserts in next cases:
/// - If `params` and `targets` differ in size.
/// - If a record indexes outside its span.
/// - If `variable` does not belong to `subject`.
ARGUS_API void read(nostd::Slice<const Target> targets,
                    nostd::Slice<const Lidar> lidars,
                    nostd::Slice<const Mirror> mirrors,
                    nostd::Slice<f32> params) noexcept;

/// @brief Writes `params` into the lidars and mirrors selected by `targets`.
/// @param targets Parameterization. `params[i]` maps to `targets[i]`
/// @param lidars Lidars updated in place
/// @param mirrors Mirrors updated in place
/// @param params Values, one per target
/// @warning Asserts in next cases:
/// - If `params` and `targets` differ in size.
/// - If a record indexes outside its span.
/// - If `variable` does not belong to `subject`.
ARGUS_API void apply(nostd::Slice<const Target> targets,
                     nostd::Slice<Lidar> lidars, nostd::Slice<Mirror> mirrors,
                     nostd::Slice<const f32> params) noexcept;

}
