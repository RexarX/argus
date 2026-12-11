#include <argus/target.h>

#include <algo_binding.hpp>
#include <binding.hpp>

#include <argus/bound.h>
#include <argus/types.h>
#include <argus/allocator.hpp>
#include <argus/error.hpp>
#include <argus/lidar.hpp>
#include <argus/mirror.hpp>
#include <argus/target.hpp>

#include <nostd/math.hpp>
#include <nostd/mem/arena.hpp>
#include <nostd/slice.hpp>
#include <nostd/types.hpp>

#include <cstddef>

namespace argus::binding {

void copy_devices(Argus_Lidar* lidars, nostd::Slice<const Lidar> lidar_values,
                  Argus_Mirror* mirrors,
                  nostd::Slice<const Mirror> mirror_values) noexcept {
    for (usize i = 0; i < lidar_values.size; ++i) {
        const auto& lidar     = lidar_values[i];
        lidars[i].position    = to_c(lidar.position);
        lidars[i].orientation = to_c(lidar.orientation);
        lidars[i].scale       = lidar.scale;
        lidars[i].distance    = lidar.distance;
    }
    copy_to_c(mirrors, mirror_values);
}

}

using namespace argus;
using namespace argus::binding;

namespace {

Argus_Status target_values(const Argus_Target* targets, usize count,
                           const Argus_Lidar* lidars, usize lidar_count,
                           const Argus_Mirror* mirrors, usize mirror_count,
                           const float* params, float* out,
                           Argus_Lidar* lidar_out,
                           Argus_Mirror* mirror_out) noexcept {
    nostd::Arena arena;
    nostd::init(&arena, {.backing = MIMALLOC_ALLOCATOR});
    Lidar_Input sensors;
    nostd::Slice<Mirror> reflectors;
    nostd::Slice<Target> native;
    auto result = convert(&arena, targets, count, &native);
    if (result == ARGUS_OK) result = copy_lidars(&sensors, lidars, lidar_count);
    if (result == ARGUS_OK) {
        result = convert(&arena, mirrors, mirror_count, &reflectors);
    }
    if (result == ARGUS_OK) {
        result = status(validate(native, sensors.lidars, reflectors).error);
    }
    if (result == ARGUS_OK) {
        if (out != nullptr) {
            read(native, sensors.lidars, reflectors, {out, count});
        } else if (count != 0) {
            apply(native, sensors.lidars, reflectors, {params, count});
            copy_devices(lidar_out, sensors.lidars, mirror_out, reflectors);
        }
    }
    destroy(&sensors);
    nostd::destroy(&arena);
    return result;
}

}

Argus_Status argus_validate_targets(const Argus_Target* targets,
                                         size_t count, size_t lidars,
                                         size_t mirrors) noexcept {
    nostd::Arena arena;
    nostd::init(&arena, {.backing = MIMALLOC_ALLOCATOR});
    nostd::Slice<Target> native;
    nostd::Slice<Lidar> sensors;
    nostd::Slice<Mirror> reflectors;
    auto result = convert(&arena, targets, count, &native);
    if (result == ARGUS_OK) {
        if (!make_slice(&arena, lidars, &sensors) ||
            !make_slice(&arena, mirrors, &reflectors)) {
            result = out_of_memory();
        } else {
            result = status(validate(native, sensors, reflectors).error);
        }
    }
    nostd::destroy(&arena);
    return result;
}

Argus_Status argus_copy_bounds(const Argus_Target* targets, size_t count,
                                    Argus_Bound* out) noexcept {
    if (!valid_span(targets, count) || !valid_span(out, count))
        return invalid("Missing bounds arrays!");
    for (usize i = 0; i < count; ++i) {
        if (!targets[i].bounded || !nostd::isfinite(targets[i].min) ||
            !nostd::isfinite(targets[i].max) ||
            targets[i].min > targets[i].max) {
            return invalid("Expected finite, ordered target bounds!");
        }
    }
    for (usize i = 0; i < count; ++i) {
        out[i] = {targets[i].min, targets[i].max};
    }
    return ARGUS_OK;
}

Argus_Status argus_read_targets(const Argus_Target* targets, size_t count,
                                     const Argus_Lidar* lidars,
                                     size_t lidar_count,
                                     const Argus_Mirror* mirrors,
                                     size_t mirror_count, float* out) noexcept {
    if (!valid_span(out, count))
        return invalid("Missing target values output!");
    return target_values(targets, count, lidars, lidar_count, mirrors,
                         mirror_count, nullptr, out, nullptr, nullptr);
}

Argus_Status argus_apply_targets(const Argus_Target* targets, size_t count,
                                      Argus_Lidar* lidars, size_t lidar_count,
                                      Argus_Mirror* mirrors,
                                      size_t mirror_count,
                                      const float* params) noexcept {
    if (!valid_span(params, count))
        return invalid("Missing target parameters!");
    return target_values(targets, count, lidars, lidar_count, mirrors,
                         mirror_count, params, nullptr, lidars, mirrors);
}
