#include <argus/allocator.hpp>
#include <argus/coverage.hpp>
#include <argus/detail/nostd_types.hpp>
#include <argus/error.hpp>
#include <argus/import.hpp>
#include <argus/lidar.hpp>
#include <argus/lidar_config.hpp>
#include <argus/math.hpp>
#include <argus/mirror.hpp>
#include <argus/optimize.hpp>
#include <argus/placement.hpp>
#include <argus/sim/backend.hpp>
#include <argus/sim/instance.hpp>
#include <argus/sim/scan.hpp>
#include <argus/sim/scene/scene.hpp>
#include <argus/target.hpp>
#include <argus/types.hpp>
#include <argus/utils/array.hpp>
#include <argus/workspace.hpp>

#include <nostd/array.hpp>
#include <nostd/defer.hpp>
#include <nostd/math.hpp>
#include <nostd/print.hpp>
#include <nostd/slice.hpp>
#include <nostd/string_view.hpp>

namespace {

using namespace argus;
namespace sim = argus::sim;

struct Preset {
    Float3 min;
    Float3 max;
    Float3 lidar;
    Float3 mirror;
    f32 yaw = 0.0f;
};

struct Metric {
    Coverage coverage;
    nostd::Slice<const u8> target_primitives;
    Facing_Limit facing{.min_facing = 0.34202014f};
    f32 area = 0.0f;
};

struct Demo {
    nostd::Array<Uint3> target_faces;
    Mesh obstacle;
    nostd::Array<u8> target_primitives;
    nostd::Array<Hit> hits;
    nostd::Array<u64> scratch;
    Pattern pattern;
    Surface surface;
    sim::Scene scene;
};

bool accept_target(const Hit& hit, void* user) noexcept {
    const auto& metric = *static_cast<const Metric*>(user);
    return hit.primitive < metric.target_primitives.size &&
           metric.target_primitives[hit.primitive] != 0 &&
           hit.facing >= metric.facing.min_facing;
}

f32 coverage_fraction(const Eval& eval, void* user) noexcept {
    auto* metric = static_cast<Metric*>(user);
    return nostd::clamp(
        1.0f - blind_area_metric(eval, &metric->coverage) / metric->area, 0.0f,
        1.0f);
}

bool in_range(Float3 point, Float3 lo, Float3 hi) noexcept {
    return point.x >= lo.x && point.x <= hi.x && point.y >= lo.y &&
           point.y <= hi.y && point.z >= lo.z && point.z <= hi.z;
}

bool select_geometry(Demo* demo, const Mesh_View& mesh, const Preset& preset,
                     f32 housing_radius) {
    if (!try_resize(&demo->target_primitives, mesh.triangles.size) ||
        !nostd::try_reserve(&demo->target_faces, mesh.triangles.size)) {
        return false;
    }
    for (usize index = 0; index < mesh.triangles.size; ++index) {
        const auto face                = mesh.triangles[index];
        const auto a                   = mesh.vertices[face.x];
        const auto b                   = mesh.vertices[face.y];
        const auto c                   = mesh.vertices[face.z];
        demo->target_primitives[index] = 0;
        if (!(get_length_squared(cross_product(b - a, c - a)) > 1e-16f)) {
            continue;
        }

        if (in_range(a, preset.min, preset.max) &&
            in_range(b, preset.min, preset.max) &&
            in_range(c, preset.min, preset.max)) {
            nostd::append(&demo->target_faces, face);
            demo->target_primitives[index] = 1;
        }
        // Include triangles overlapping either device's full swept bounds.
        const auto overlaps = [a, b, c](Float3 center, Float3 extent) noexcept {
            const auto lo = center - extent;
            const auto hi = center + extent;
            return nostd::min(a.x, nostd::min(b.x, c.x)) <= hi.x &&
                   nostd::min(a.y, nostd::min(b.y, c.y)) <= hi.y &&
                   nostd::min(a.z, nostd::min(b.z, c.z)) <= hi.z &&
                   nostd::max(a.x, nostd::max(b.x, c.x)) >= lo.x &&
                   nostd::max(a.y, nostd::max(b.y, c.y)) >= lo.y &&
                   nostd::max(a.z, nostd::max(b.z, c.z)) >= lo.z;
        };
        const auto radius = nostd::max(housing_radius, 0.17f);
        if (!overlaps(preset.lidar, {.x = 1.0f + radius,
                                     .y = 0.35f + radius,
                                     .z = 1.0f + radius}) &&
            !overlaps(preset.mirror, {.x = 1.73f, .y = 1.08f, .z = 1.73f})) {
            continue;
        }
        const auto base = static_cast<u32>(demo->obstacle.vertices.size);
        if (!try_reserve_growing(&demo->obstacle.vertices, base + 3) ||
            !try_reserve_growing(&demo->obstacle.triangles,
                                 demo->obstacle.triangles.size + 1)) {
            return false;
        }
        nostd::append(&demo->obstacle.vertices, a);
        nostd::append(&demo->obstacle.vertices, b);
        nostd::append(&demo->obstacle.vertices, c);
        nostd::append(&demo->obstacle.triangles, {base, base + 1, base + 2});
    }
    return demo->target_faces.size != 0 && demo->obstacle.triangles.size != 0;
}

bool build_metric(Demo* demo, Metric* metric, const Mesh_View& mesh,
                  const Preset& preset, f32 voxel) {
    constexpr Float3 margin = {.x = 0.25f, .y = 0.25f, .z = 0.25f};
    const auto span         = (preset.max - preset.min + 2.0f * margin) / voxel;
    const Grid grid{.min   = preset.min - margin,
                    .voxel = voxel,
                    .dims  = {.x = static_cast<u32>(nostd::ceil(span.x)),
                              .y = static_cast<u32>(nostd::ceil(span.y)),
                              .z = static_cast<u32>(nostd::ceil(span.z))}};
    const auto sampled = surface_voxels(
        {}, {.vertices = mesh.vertices, .triangles = demo->target_faces}, grid);
    if (!is_success(sampled)) return false;
    destroy(&demo->surface);
    demo->surface = sampled.value;
    metric->area  = 0.0f;
    for (const auto area : demo->surface.area) {
        metric->area += area;
    }
    constexpr static u8 GROUPS[]   = {0};
    constexpr static f32 WEIGHTS[] = {1.0f};
    metric->coverage = {.grid          = grid,
                        .targets       = demo->surface.voxels,
                        .area          = demo->surface.area,
                        .groups        = nostd::create_slice(GROUPS, 1),
                        .group_weights = nostd::create_slice(WEIGHTS, 1),
                        .accept        = accept_target,
                        .accept_user   = metric};
    metric->target_primitives = demo->target_primitives;
    return metric->area > 0.0f &&
           try_resize(&demo->scratch,
                      scratch_words(demo->surface.voxels.size, 1));
}

int run(Demo* demo, const Mesh_View& mesh, const Preset& preset,
        const Lidar_Config& config) {
    using enum Variable;
    using enum Subject;
    const auto eye    = preset.lidar;
    const auto center = preset.mirror;
    auto pattern      = create_ray_pattern(config.pattern);
    if (!is_success(pattern)) return 1;
    demo->pattern = pattern.value;

    Metric metric;
    const auto& collider = config.collider;
    const f32 radius =
        get_length(collider.half_extent) + get_length(collider.center);
    if (!select_geometry(demo, mesh, preset, radius) ||
        !build_metric(demo, &metric, mesh, preset, 0.5f) ||
        !try_resize(&demo->hits, demo->pattern.directions.size)) {
        nostd::println("Could not prepare Bistro geometry or scan buffers");
        return 1;
    }

    const Lidar initial_lidar = {
        .pattern     = create_view(demo->pattern),
        .position    = eye,
        .orientation = {.yaw = preset.yaw, .pitch = -0.15f},
        .scale       = config.scan_angle_scale,
        .distance    = config.range};
    const Mirror initial_mirror = {.position    = center,
                                   .orientation = {.yaw = preset.yaw + 2.3f},
                                   .extent = {.width = 1.2f, .height = 0.8f}};
    Placement_Limit lidar_limits[] = {
        {.variable = X, .bound = {.min = eye.x - 1.0f, .max = eye.x + 1.0f}},
        {.variable = Y, .bound = {.min = eye.y - 0.35f, .max = eye.y + 0.35f}},
        {.variable = Z, .bound = {.min = eye.z - 1.0f, .max = eye.z + 1.0f}},
        {.variable = YAW,
         .bound    = {.min = preset.yaw - 1.4f, .max = preset.yaw + 1.4f}},
        {.variable = PITCH, .bound = {.min = -0.75f, .max = 0.45f}},
        {.variable = ROLL, .bound = {.min = 0.0f, .max = 0.0f}},
    };
    Placement_Limit mirror_limits[] = {
        {.variable = X,
         .bound    = {.min = center.x - 1.0f, .max = center.x + 1.0f}},
        {.variable = Y,
         .bound    = {.min = center.y - 0.35f, .max = center.y + 0.35f}},
        {.variable = Z,
         .bound    = {.min = center.z - 1.0f, .max = center.z + 1.0f}},
        {.variable = YAW,
         .bound    = {.min = preset.yaw + 0.6f, .max = preset.yaw + 4.1f}},
        {.variable = PITCH, .bound = {.min = -0.65f, .max = 0.65f}},
        {.variable = ROLL, .bound = {.min = 0.0f, .max = 0.0f}},
    };
    const Collision_Mesh obstacle      = {.mesh = create_view(demo->obstacle)};
    const Placement_Setting settings[] = {
        {.device = {.subject  = LIDAR,
                    .collider = {.kind        = Collider_Kind::BOX,
                                 .center      = collider.center,
                                 .half_extent = collider.half_extent}},
         .limits = nostd::create_slice(lidar_limits, 6)},
        {.device = {.subject = MIRROR},
         .limits = nostd::create_slice(mirror_limits, 6)},
    };
    const Placement_Setup setup = {
        .settings  = nostd::create_slice(settings, 2),
        .obstacles = nostd::create_slice(&obstacle, 1)};
    const Term term = {
        .metric = coverage_fraction, .user = &metric, .weight = 1.0f};
    Problem problem     = {.terms       = nostd::create_slice(&term, 1),
                           .scene       = demo->scene,
                           .max_bounces = 1};
    auto lidar          = initial_lidar;
    auto mirror         = initial_mirror;
    Workspace workspace = {.problem = &problem,
                           .lidars  = nostd::create_slice(&lidar, 1),
                           .mirrors = nostd::create_slice(&mirror, 1),
                           .hits    = demo->hits,
                           .scratch = demo->scratch};
    Float3x3 lidar_rotation;
    Float3x3 mirror_rotation;
    const auto lidar_frame  = nostd::create_slice(&lidar_rotation, 1);
    const auto mirror_frame = nostd::create_slice(&mirror_rotation, 1);
    Placement_Report report;
    const auto baseline = preview_placement(setup, &workspace, lidar_frame,
                                            mirror_frame, &report);
    if (!is_success(baseline) || !baseline.value.feasible) {
        nostd::println("Could not evaluate the initial placement");
        return 1;
    }

    lidar           = initial_lidar;
    mirror          = initial_mirror;
    report          = {};
    const auto best = optimize_placement(
        setup, &workspace, lidar_frame, mirror_frame,
        {.seed = 0, .evaluations = 256, .method = Search_Method::HYBRID},
        &report);
    if (!is_success(best) || report.verification_scans != 1) {
        nostd::println(
            "Could not verify the optimized placement (%; % evaluations, % "
            "verification scans)",
            to_string(best.error), report.evaluations,
            report.verification_scans);
        return 1;
    }

    nostd::println("Baseline coverage % percent",
                   nostd::as_fixed(100.0f * baseline.value.value, 2));
    nostd::println("Verified coverage % percent",
                   nostd::as_fixed(100.0f * best.value, 2));
    nostd::println(
        "Gain % percentage points",
        nostd::as_fixed(100.0f * (best.value - baseline.value.value), 2));
    return 0;
}

}

int main(int argc, const char* argv[]) {
    const auto kind =
        argc > 1 ? nostd::String_View{argv[1]} : nostd::String_View{};
    if (argc != 4 || (kind != "interior" && kind != "exterior")) {
        nostd::println(
            "usage: bistro_example <interior|exterior> <FBX> <lidar.json>");
        return 1;
    }

    const auto preset =
        kind == "interior"
            ? Preset{.min    = {.x = -0.8f, .y = 0.2f, .z = -11.0f},
                     .max    = {.x = 10.0f, .y = 4.0f, .z = 3.0f},
                     .lidar  = {.x = 2.0f, .y = 1.8f, .z = -7.0f},
                     .mirror = {.x = 3.5f, .y = 1.5f, .z = -4.5f},
                     .yaw    = 0.0f}
            : Preset{.min    = {.x = -8.0f, .y = -0.2f, .z = -8.0f},
                     .max    = {.x = 8.0f, .y = 4.5f, .z = 8.0f},
                     .lidar  = {.x = -1.0f, .y = 1.6f, .z = -3.0f},
                     .mirror = {.x = 1.0f, .y = 1.6f, .z = 0.0f},
                     .yaw    = 0.0f};
    auto loaded = argus::import_mesh(argv[2]);
    if (!argus::is_success(loaded)) return 1;
    defer {
        argus::destroy(&loaded.value);
    };
    auto config = load_lidar_config(argv[3]);
    if (!argus::is_success(config) ||
        config.value.collider.kind != Scene_Collider_Kind::BOX) {
        nostd::println("Expected a LiDAR preset with a box collider!");
        argus::destroy(&config.value);
        return 1;
    }
    defer {
        argus::destroy(&config.value);
    };

    const auto mesh      = argus::create_view(loaded.value);
    const auto instance  = argus::sim::create_instance(sim::Backend::EMBREE);
    const auto allocator = argus::get_default_allocator();
    Demo demo            = {.target_faces      = {.allocator = allocator},
                            .obstacle          = argus::create_mesh_with(allocator),
                            .target_primitives = {.allocator = allocator},
                            .hits              = {.allocator = allocator},
                            .scratch           = {.allocator = allocator}};
    defer {
        argus::destroy(&demo.pattern);
        argus::destroy(&demo.surface);
        nostd::destroy(&demo.scratch);
        nostd::destroy(&demo.hits);
        nostd::destroy(&demo.target_primitives);
        argus::destroy(&demo.obstacle);
        nostd::destroy(&demo.target_faces);
    };

    int status = 1;
    if (argus::is_success(instance)) {
        const auto scene = argus::sim::create_scene(instance.value, mesh);
        if (argus::is_success(scene)) {
            defer {
                argus::sim::destroy(scene.value);
            };
            demo.scene = scene.value;
            status     = run(&demo, mesh, preset, config.value);
        }
        argus::sim::destroy(instance.value);
    }
    return status;
}
