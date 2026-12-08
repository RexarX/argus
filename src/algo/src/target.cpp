#include <argus/target.hpp>

#include <argus/bound.hpp>
#include <argus/detail/nostd_types.hpp>
#include <argus/error.hpp>
#include <argus/lidar.hpp>
#include <argus/mirror.hpp>

#include <nostd/assert.hpp>
#include <nostd/math.hpp>
#include <nostd/slice.hpp>

namespace argus {

namespace {

[[nodiscard]] constexpr bool on_lidar(Variable variable) noexcept {
    switch (variable) {
        using enum Variable;
        case X:
        case Y:
        case Z:
        case YAW:
        case PITCH:
        case ROLL:
        case SCALE:
        case RANGE:
            return true;
        case WIDTH:
        case HEIGHT:
            return false;
    }
    return false;
}

[[nodiscard]] constexpr bool on_mirror(Variable variable) noexcept {
    switch (variable) {
        using enum Variable;
        case X:
        case Y:
        case Z:
        case YAW:
        case PITCH:
        case ROLL:
        case WIDTH:
        case HEIGHT:
            return true;
        case SCALE:
        case RANGE:
            return false;
    }
    return false;
}

[[nodiscard]] constexpr bool positive_minimum(Variable variable) noexcept {
    return variable == Variable::SCALE || variable == Variable::RANGE ||
           variable == Variable::WIDTH || variable == Variable::HEIGHT;
}

[[nodiscard]] f32* field(Lidar* lidar, Variable variable) noexcept {
    switch (variable) {
        using enum Variable;
        case X:
            return &lidar->position.x;
        case Y:
            return &lidar->position.y;
        case Z:
            return &lidar->position.z;
        case YAW:
            return &lidar->orientation.yaw;
        case PITCH:
            return &lidar->orientation.pitch;
        case ROLL:
            return &lidar->orientation.roll;
        case SCALE:
            return &lidar->scale;
        case RANGE:
            return &lidar->distance;
        case WIDTH:
        case HEIGHT:
            break;
    }
    NOSTD_ASSERT(false, "Variable '%' is not on a lidar!", to_string(variable));
    return &lidar->position.x;
}

[[nodiscard]] f32* field(Mirror* mirror, Variable variable) noexcept {
    switch (variable) {
        using enum Variable;
        case X:
            return &mirror->position.x;
        case Y:
            return &mirror->position.y;
        case Z:
            return &mirror->position.z;
        case YAW:
            return &mirror->orientation.yaw;
        case PITCH:
            return &mirror->orientation.pitch;
        case ROLL:
            return &mirror->orientation.roll;
        case WIDTH:
            return &mirror->extent.width;
        case HEIGHT:
            return &mirror->extent.height;
        case SCALE:
        case RANGE:
            break;
    }
    NOSTD_ASSERT(false, "Variable '%' is not on a mirror!",
                 to_string(variable));
    return &mirror->position.x;
}

[[nodiscard]] constexpr usize subject_count(Subject subject, usize lidars,
                                            usize mirrors) noexcept {
    return subject == Subject::LIDAR ? lidars : mirrors;
}

}

auto validate(nostd::Slice<const Target> targets,
              nostd::Slice<const Lidar> lidars,
              nostd::Slice<const Mirror> mirrors) noexcept -> Result<void> {
    for (usize index = 0; index < targets.size; ++index) {
        const Target& target = targets[index];
        if (target.subject != Subject::LIDAR &&
            target.subject != Subject::MIRROR) {
            return {.error = fail(Error::INVALID,
                                  "Target '%': unknown subject!", index)};
        }
        if (to_string(target.variable) == "Unknown") [[unlikely]] {
            return {.error = fail(Error::INVALID,
                                  "Target '%': unknown variable '%'!", index,
                                  to_string(target.variable))};
        }
        if (target.bounded &&
            (!nostd::isfinite(target.min) || !nostd::isfinite(target.max) ||
             target.min > target.max)) [[unlikely]] {
            return {.error = fail(Error::INVALID,
                                  "Target '%': invalid bounds [% to %]!", index,
                                  target.min, target.max)};
        }
        if (target.bounded && target.variable == Variable::PITCH &&
            (target.min <= -nostd::F32_HALF_PI ||
             target.max >= nostd::F32_HALF_PI)) {
            return {
                .error = fail(
                    Error::INVALID,
                    "Target '%': pitch bounds must be inside (-pi/2, pi/2)!",
                    index)};
        }
        if (target.bounded && positive_minimum(target.variable) &&
            target.min <= 0.0F) [[unlikely]] {
            return {.error =
                        fail(Error::INVALID,
                             "Target '%': '%' requires a positive minimum!",
                             index, to_string(target.variable))};
        }

        const bool fits = target.subject == Subject::LIDAR
                              ? on_lidar(target.variable)
                              : on_mirror(target.variable);
        if (!fits) [[unlikely]] {
            return {
                .error = fail(
                    Error::INVALID,
                    "Target '%': variable '%' does not belong to subject %!",
                    index, to_string(target.variable),
                    static_cast<s32>(target.subject))};
        }

        const usize count =
            subject_count(target.subject, lidars.size, mirrors.size);
        if (static_cast<usize>(target.index) >= count) [[unlikely]] {
            return {.error = fail(Error::INVALID,
                                  "Target '%': index=% out of range (count=%)!",
                                  index, target.index, count)};
        }

        for (usize earlier = 0; earlier < index; ++earlier) {
            const Target& other = targets[earlier];
            if (other.subject == target.subject &&
                other.index == target.index &&
                other.variable == target.variable) [[unlikely]] {
                return {.error =
                            fail(Error::INVALID,
                                 "Target '%' duplicates target '%' on index % "
                                 "variable=%!",
                                 index, earlier, target.index,
                                 to_string(target.variable))};
            }
        }
    }
    return {};
}

void copy_bounds(nostd::Slice<const Target> targets,
                 nostd::Slice<Bound> bounds) noexcept {
    NOSTD_ASSERT(bounds.size == targets.size);

    for (usize index = 0; index < targets.size; ++index) {
        NOSTD_ASSERT(targets[index].bounded);
        NOSTD_ASSERT(targets[index].min <= targets[index].max);
        bounds[index].min = targets[index].min;
        bounds[index].max = targets[index].max;
    }
}

void read(nostd::Slice<const Target> targets, nostd::Slice<const Lidar> lidars,
          nostd::Slice<const Mirror> mirrors,
          nostd::Slice<f32> params) noexcept {
    NOSTD_ASSERT(params.size == targets.size);

    for (usize index = 0; index < targets.size; ++index) {
        const Target& target = targets[index];
        const usize count =
            subject_count(target.subject, lidars.size, mirrors.size);
        NOSTD_ASSERT(static_cast<usize>(target.index) < count);
        if (target.subject == Subject::LIDAR) {
            NOSTD_ASSERT(on_lidar(target.variable));
            params[index] = *field(const_cast<Lidar*>(&lidars[target.index]),
                                   target.variable);
            continue;
        }
        NOSTD_ASSERT(on_mirror(target.variable));
        params[index] = *field(const_cast<Mirror*>(&mirrors[target.index]),
                               target.variable);
    }
}

void apply(nostd::Slice<const Target> targets, nostd::Slice<Lidar> lidars,
           nostd::Slice<Mirror> mirrors,
           nostd::Slice<const f32> params) noexcept {
    NOSTD_ASSERT(params.size == targets.size);

    for (usize index = 0; index < targets.size; ++index) {
        const Target& target = targets[index];
        const usize count =
            subject_count(target.subject, lidars.size, mirrors.size);
        NOSTD_ASSERT(static_cast<usize>(target.index) < count);
        if (target.subject == Subject::LIDAR) {
            NOSTD_ASSERT(on_lidar(target.variable));
            *field(&lidars[target.index], target.variable) = params[index];
            continue;
        }
        NOSTD_ASSERT(on_mirror(target.variable));
        *field(&mirrors[target.index], target.variable) = params[index];
    }
}

}
