#include <argus/detail/nostd_types.hpp>
#include <argus/error.hpp>
#include <argus/import.hpp>
#include <argus/lidar.hpp>
#include <argus/lidar_config.hpp>
#include <argus/scene_config.hpp>
#include <argus/sim/backend.hpp>
#include <argus/sim/entity.hpp>
#include <argus/sim/instance.hpp>
#include <argus/sim/scene/manager.hpp>
#include <argus/sim/systems/entities.hpp>
#include <argus/sim/systems/scan.hpp>
#include <argus/sim/systems/trace.hpp>
#include <argus/sim/world.hpp>
#include <argus/types.hpp>

#ifdef ARGUS_ENABLE_SCENE_PLACEMENT
#include <argus/coverage.hpp>
#include <argus/scene_placement.hpp>
#endif

#include <nostd/defer.hpp>
#include <nostd/print.hpp>
#include <nostd/slice.hpp>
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
            defer {
                destroy(&pattern.value);
            };
            const auto entity = sim::add_lidar_entity(
                world, device.position, device.orientation,
                lidar.scan_angle_scale, lidar.range, &pattern.value);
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

usize get_hit_count(nostd::Slice<const Hit> samples) noexcept {
    usize hits = 0;
    for (const Hit& hit : samples) {
        if (hit.hit) ++hits;
    }
    return hits;
}

void print_scan(const sim::Scan_State& scan, nostd::String_View step) {
    nostd::println("% scan: % rays, % hits", step, scan.hits.size,
                   get_hit_count(scan.hits));
}

int run_scans(sim::World* world, sim::Scene_Manager* scenes,
              sim::Scene_Handle active, sim::Instance instance,
              const Scene_Config& config) {
    const auto lidar = add_devices(world, config);
    if (!is_success(lidar)) return 1;

    auto meshes = sim::create_mesh_sync_state_with();
    auto scan   = sim::create_scan_state_with();
    defer {
        sim::destroy(&scan);
        sim::destroy(world, &meshes);
    };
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

    return status;
}

#ifdef ARGUS_ENABLE_SCENE_PLACEMENT
auto optimize_layout(Scene_Config* config, sim::Instance instance) noexcept
    -> Result<void> {
    const Term hit_count = {
        .metric =
            [](const Eval& eval, void*) noexcept {
                return static_cast<f32>(get_hit_count(eval.hits));
            },
        .weight = 1.0f};
    // prepare_scene takes optimizer.worker_count and optimizer.batch_size
    // from the loaded scene config.
    if (config->search.worker_count == 0) {
        nostd::println("Optimizer: default worker count, batch size %",
                       config->search.batch_size);
    } else {
        nostd::println("Optimizer: worker limit %, batch size %",
                       config->search.worker_count, config->search.batch_size);
    }

    const auto prepared =
        prepare_scene(*config, instance, {.terms = {&hit_count, 1}});
    if (!is_success(prepared)) return {.error = prepared.error};

    const auto winner = optimize_scene(prepared.value);
    auto error        = winner.error;
    defer {
        destroy(prepared.value);
    };
    if (is_success(winner)) {
        error = apply_scene_winner(config, *prepared.value).error;
        if (error == Error::NONE) {
            nostd::println("Optimized layout: % ray hits", winner.value);
        }
    }
    return {.error = error};
}
#endif

int run(Scene_Config* config, [[maybe_unused]] bool optimize) {
    const auto instance = sim::create_instance(sim::Backend::EMBREE);
    if (!is_success(instance)) return 1;
    defer {
        sim::destroy(instance.value);
    };

#ifdef ARGUS_ENABLE_SCENE_PLACEMENT
    if (optimize && !is_success(optimize_layout(config, instance.value))) {
        return 1;
    }
#endif

    auto scenes = sim::create_scene_manager_with();
    defer {
        sim::destroy(&scenes);
    };
    auto world = sim::create_world_with();
    defer {
        sim::destroy(&world);
    };
    auto geometry = import_scene(config->environment.data);
    int status    = 1;
    if (is_success(geometry)) {
        const auto active = sim::load_scene(&scenes, geometry.value);
        defer {
            destroy(&geometry.value);
        };
        if (is_success(active)) {
            status = run_scans(&world, &scenes, active.value, instance.value,
                               *config);
        }
    }

    return status;
}

}

int main(int argc, const char* argv[]) {
#ifdef ARGUS_ENABLE_SCENE_PLACEMENT
    const bool optimize =
        argc == 3 && nostd::String_View{argv[2]} == "--optimize";
    if (argc != 2 && !optimize) {
        nostd::println("usage: scene_example <scene.json> [--optimize]");
        return 1;
    }
#else
    constexpr bool optimize = false;
    if (argc != 2) {
        nostd::println("usage: scene_example <scene.json>");
        return 1;
    }
#endif

    auto config = argus::load_scene_config(argv[1]);
    if (!argus::is_success(config)) return 1;
    defer {
        argus::destroy(&config.value);
    };
    const int status = run(&config.value, optimize);
    return status;
}
