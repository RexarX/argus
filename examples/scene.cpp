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

#include <nostd/array.hpp>
#include <nostd/defer.hpp>
#include <nostd/math.hpp>
#include <nostd/mem/allocator.hpp>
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
auto create_coverage_grid(Mesh_View mesh,
                          const Scene_Coverage& settings) noexcept
    -> Result<Grid> {
    if (nostd::is_empty(mesh.vertices)) {
        return {.error =
                    fail(Error::INVALID,
                         "Environment mesh has no vertices for coverage!")};
    }

    Float3 minimum = mesh.vertices[0];
    Float3 maximum = mesh.vertices[0];
    for (const Float3 vertex : mesh.vertices) {
        if (!nostd::isfinite(vertex.x) || !nostd::isfinite(vertex.y) ||
            !nostd::isfinite(vertex.z)) {
            return {.error = fail(Error::INVALID,
                                  "Environment has non-finite vertices!")};
        }
        minimum.x = nostd::min(minimum.x, vertex.x);
        minimum.y = nostd::min(minimum.y, vertex.y);
        minimum.z = nostd::min(minimum.z, vertex.z);
        maximum.x = nostd::max(maximum.x, vertex.x);
        maximum.y = nostd::max(maximum.y, vertex.y);
        maximum.z = nostd::max(maximum.z, vertex.z);
    }

    const Float3 extent = maximum - minimum;
    Uint3 dims          = settings.dims;
    const f64 x =
        nostd::ceil(static_cast<f64>(extent.x) / settings.voxel) + 2.0;
    const f64 y =
        nostd::ceil(static_cast<f64>(extent.y) / settings.voxel) + 2.0;
    const f64 z =
        nostd::ceil(static_cast<f64>(extent.z) / settings.voxel) + 2.0;
    if (x > nostd::U32_MAX || y > nostd::U32_MAX || z > nostd::U32_MAX) {
        return {.error = fail(Error::INVALID,
                              "Coverage grid dimensions are too large!")};
    }
    if (dims.x == 0 && dims.y == 0 && dims.z == 0) {
        dims = {.x = static_cast<u32>(x),
                .y = static_cast<u32>(y),
                .z = static_cast<u32>(z)};
    } else if (dims.x < x || dims.y < y || dims.z < z) {
        return {.error = fail(Error::INVALID,
                              "Coverage grid dimensions must enclose "
                              "environment with one-voxel padding!")};
    }

    const u64 xy = static_cast<u64>(dims.x) * dims.y;
    if (xy > nostd::U32_MAX / dims.z) {
        return {.error =
                    fail(Error::INVALID, "Coverage grid has too many voxels!")};
    }

    const Float3 span = {.x = settings.voxel * static_cast<f32>(dims.x),
                         .y = settings.voxel * static_cast<f32>(dims.y),
                         .z = settings.voxel * static_cast<f32>(dims.z)};
    if (!nostd::isfinite(span.x) || !nostd::isfinite(span.y) ||
        !nostd::isfinite(span.z)) {
        return {.error =
                    fail(Error::INVALID, "Coverage grid span is too large!")};
    }

    const Float3 offset   = (span - extent) * 0.5F;
    const Float3 grid_min = minimum - offset;
    if (!nostd::isfinite(grid_min.x) || !nostd::isfinite(grid_min.y) ||
        !nostd::isfinite(grid_min.z)) {
        return {.error = fail(Error::INVALID,
                              "Coverage grid origin is not finite!")};
    }
    return {.value = {.min = grid_min, .voxel = settings.voxel, .dims = dims}};
}

auto optimize_layout(Scene_Config* config, sim::Instance instance) noexcept
    -> Result<void> {
    auto environment = import_mesh(config->environment.data);
    if (!is_success(environment)) return {.error = environment.error};
    defer {
        destroy(&environment.value);
    };

    const auto grid =
        create_coverage_grid(create_view(environment.value), config->coverage);
    if (!is_success(grid)) return {.error = grid.error};
    auto surface =
        surface_voxels({}, create_view(environment.value), grid.value);
    if (!is_success(surface)) return {.error = surface.error};
    if (nostd::is_empty(surface.value.voxels)) {
        destroy(&surface.value);
        return {.error = fail(Error::INVALID,
                              "Environment has no target surface voxels!")};
    }
    defer {
        destroy(&surface.value);
    };

    usize lidar_count = 0;
    for (const auto& device : config->devices) {
        lidar_count += device.config.kind == Scene_Device_Kind::LIDAR;
    }
    if (lidar_count == 0) {
        return {.error = fail(Error::INVALID,
                              "Coverage optimization requires a LiDAR!")};
    }
    nostd::Array<u8> groups = {.allocator = get_default_allocator()};
    defer {
        nostd::destroy(&groups);
    };
    if (!try_resize(&groups, lidar_count)) {
        return {.error = fail(Error::OUT_OF_MEMORY,
                              "Could not allocate LiDAR coverage groups!")};
    }
    for (u8& group : groups) {
        group = 0;
    }

    const f32 group_weight = 1.0F;
    Coverage coverage{.grid    = grid.value,
                      .targets = nostd::create_slice(surface.value.voxels.data,
                                                     surface.value.voxels.size),
                      .groups  = nostd::create_slice(groups.data, groups.size),
                      .group_weights = nostd::create_slice(&group_weight, 1)};
    const Term coverage_term = {
        .metric = coverage_metric, .user = &coverage, .weight = 1.0F};

    nostd::println("Coverage grid % x % x % voxels at % m", grid.value.dims.x,
                   grid.value.dims.y, grid.value.dims.z, grid.value.voxel);
    // prepare_scene takes optimizer.worker_count and optimizer.batch_size
    // from the loaded scene config.
    if (config->search.worker_count == 0) {
        nostd::println("Optimizer: default worker count, batch size %",
                       config->search.batch_size);
    } else {
        nostd::println("Optimizer: worker limit %, batch size %",
                       config->search.worker_count, config->search.batch_size);
    }

    const auto prepared = prepare_scene(
        *config, instance,
        {.terms         = {&coverage_term, 1},
         .scratch_words = scratch_words(surface.value.voxels.size, 1)});
    if (!is_success(prepared)) return {.error = prepared.error};

    const auto winner = optimize_scene(prepared.value);
    auto error        = winner.error;
    defer {
        destroy(prepared.value);
    };
    if (is_success(winner)) {
        error = apply_scene_winner(config, *prepared.value).error;
        if (error == Error::NONE) {
            nostd::println("Optimized layout: % coverage",
                           winner.value * 100.0F);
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
