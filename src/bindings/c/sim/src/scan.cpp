#include <argus/sim/scan.h>

#include <binding.hpp>
#include <sim_binding.hpp>

#include <argus/sim/scene/scene.h>
#include <argus/types.h>
#include <argus/math.hpp>
#include <argus/mirror.hpp>
#include <argus/sim/scan.hpp>
#include <argus/sim/scene/scene.hpp>
#include <argus/types.hpp>

#include <nostd/array.hpp>
#include <nostd/defer.hpp>
#include <nostd/types.hpp>

#include <cstddef>
#include <cstdint>

using namespace argus;
using namespace argus::binding;

Argus_Status argus_sim_get_ray_count(const Argus_Lidar* lidars, size_t count,
                                     size_t* out) noexcept {
    return count_rays(lidars, count, out);
}

Argus_Status argus_sim_cast(const Argus_Scene* scene, const Argus_Lidar* lidars,
                            size_t lidar_count, const Argus_Mirror* mirrors,
                            size_t mirror_count, uint8_t max_bounces,
                            Argus_Hit* hits, size_t hit_count,
                            const Argus_Rotation* lidar_rotations,
                            const Argus_Rotation* mirror_rotations) noexcept {
    const auto native = get_native_scene(scene);
    usize rays        = 0;
    auto result       = count_rays(lidars, lidar_count, &rays);
    if (result != ARGUS_OK) return result;
    if (!sim::is_valid(native) || !valid_span(hits, hit_count) ||
        hit_count != rays || mirror_count > nostd::U16_MAX) {
        return invalid("Invalid scene, mirror count, or scan output!");
    }
    Lidar_Input sensors = {};
    nostd::Array<Mirror> reflectors;
    nostd::Array<Float3x3> lidar_frames;
    nostd::Array<Float3x3> mirror_frames;
    nostd::Array<Hit> output;
    defer {
        destroy(&sensors);
        nostd::destroy(&reflectors);
        nostd::destroy(&lidar_frames);
        nostd::destroy(&mirror_frames);
        nostd::destroy(&output);
    };
    result = copy_lidars(&sensors, lidars, lidar_count);
    if (result == ARGUS_OK)
        result = copy_from_c(&reflectors, mirrors, mirror_count);
    if (result == ARGUS_OK && lidar_rotations != nullptr) {
        result = copy_from_c(&lidar_frames, lidar_rotations, lidar_count);
    }
    if (result == ARGUS_OK && mirror_rotations != nullptr) {
        result = copy_from_c(&mirror_frames, mirror_rotations, mirror_count);
    }
    if (result == ARGUS_OK) {
        if (!allocate(&output, hit_count)) {
            result = out_of_memory();
        } else {
            result = status(sim::cast(native, sensors.lidars, reflectors,
                                      max_bounces, output, lidar_frames,
                                      mirror_frames)
                                .error);
        }
    }
    if (result == ARGUS_OK) copy_to_c(hits, output);
    return result;
}
