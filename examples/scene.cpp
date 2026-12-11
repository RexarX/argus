#include <argus/detail/nostd_types.hpp>
#include <argus/sim/entity.hpp>
#include <argus/error.hpp>
#include <argus/import.hpp>
#include <argus/lidar.hpp>
#include <argus/lidar_config.hpp>
#include <argus/scene_config.hpp>
#include <argus/sim/backend.hpp>
#include <argus/sim/instance.hpp>
#include <argus/sim/scene/manager.hpp>
#include <argus/sim/systems/entities.hpp>
#include <argus/sim/systems/scan.hpp>
#include <argus/sim/systems/trace.hpp>
#include <argus/sim/world.hpp>
#include <argus/types.hpp>

#include <nostd/print.hpp>
#include <nostd/string_view.hpp>

namespace {

using namespace argus;
namespace sim = argus::sim;

auto add_devices(sim::World* world, const Scene_Config& config) noexcept
    -> Result<sim::Entity> {
    sim::Entity first_lidar = sim::INVALID_ENTITY;
    for (const auto& device : config.devices) {
        if (device.mount.triangles.size != 0) {
            return {.error = fail(Error::UNSUPPORTED,
                                  "This example requires unmounted devices!")};
        }

        if (device.config.kind == Scene_Device_Kind::LIDAR) {
            const auto& lidar = device.config.lidar;
            auto pattern      = create_ray_pattern(lidar.pattern);
            if (!is_success(pattern)) return {.error = pattern.error};
            const auto entity = sim::add_lidar_entity(
                world, device.position, device.orientation,
                lidar.scan_angle_scale, lidar.range, &pattern.value);
            destroy(&pattern.value);
            if (!is_valid(entity)) {
                return {.error =
                            fail(Error::OUT_OF_MEMORY, "Could not add LiDAR!")};
            }
            if (!is_valid(first_lidar)) first_lidar = entity;
        } else if (!is_valid(sim::add_mirror_entity(
                       world, device.position, device.orientation,
                       device.config.mirror.mirror_size))) {
            return {.error =
                        fail(Error::OUT_OF_MEMORY, "Could not add mirror!")};
        }
    }

    if (!is_valid(first_lidar)) {
        return {.error = fail(Error::INVALID, "This example needs a LiDAR!")};
    }
    return {.value = first_lidar};
}

void print_scan(const sim::Scan_State& scan, nostd::String_View step) {
    usize hits = 0;
    for (const Hit& hit : scan.hits) {
        if (hit.hit) ++hits;
    }
    nostd::println("% scan: % rays, % hits", step, scan.hits.size, hits);
}

int run_scans(sim::World* world, sim::Scene_Manager* scenes,
              sim::Scene_Handle active, sim::Instance instance,
              const Scene_Config& config) {
    const auto lidar = add_devices(world, config);
    if (!is_success(lidar)) return 1;

    auto meshes      = sim::create_mesh_sync_state_with();
    auto scan        = sim::create_scan_state_with();
    scan.max_bounces = 1;
    int status       = 1;
    if (is_success(sim::update_trace(scenes, instance, active)) &&
        is_success(
            sim::update_mesh_entities(world, &meshes, *scenes, active)) &&
        is_success(sim::update_scan(*world, &scan, *scenes, active))) {
        print_scan(scan, "Initial");
        auto pose = sim::get_pose(*world, lidar.value);
        pose.position.x += 0.1f;
        sim::set_pose(world, lidar.value, pose);
        if (is_success(sim::update_scan(*world, &scan, *scenes, active))) {
            print_scan(scan, "Moved LiDAR");
            status = 0;
        }
    }

    sim::destroy(&scan);
    sim::destroy(world, &meshes);
    return status;
}

int run(const Scene_Config& config) {
    const auto instance = sim::create_instance(sim::Backend::EMBREE);
    if (!is_success(instance)) return 1;

    auto scenes   = sim::create_scene_manager_with();
    auto world    = sim::create_world_with();
    auto geometry = import_scene(config.environment.data);
    int status    = 1;
    if (is_success(geometry)) {
        const auto active = sim::load_scene(&scenes, geometry.value);
        destroy(&geometry.value);
        if (is_success(active)) {
            status = run_scans(&world, &scenes, active.value, instance.value,
                               config);
        }
    }

    sim::destroy(&world);
    sim::destroy(&scenes);
    sim::destroy(instance.value);
    return status;
}

}

int main(int argc, const char* argv[]) {
    if (argc != 2) {
        nostd::println("usage: scene_example <scene.json>");
        return 1;
    }

    auto config = argus::load_scene_config(argv[1]);
    if (!argus::is_success(config)) return 1;
    const int status = run(config.value);
    argus::destroy(&config.value);
    return status;
}
