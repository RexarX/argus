#include <argus/allocator.hpp>
#include <argus/coverage.hpp>
#include <argus/detail/nostd_types.hpp>
#include <argus/error.hpp>
#include <argus/lidar.hpp>
#include <argus/log.hpp>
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

s32 report_error(nostd::String_View operation, Error error) {
    log::error("% failed (%)", operation, to_string(error));
    return 1;
}

void add_box(nostd::Static_Array<Float3, 16>* vertices,
             nostd::Static_Array<Uint3, 24>* triangles, Float3 lo, Float3 hi) {
    const auto base       = static_cast<u32>(vertices->size);
    const Float3 corner[] = {
        {.x = lo.x, .y = lo.y, .z = lo.z}, {.x = hi.x, .y = lo.y, .z = lo.z},
        {.x = hi.x, .y = hi.y, .z = lo.z}, {.x = lo.x, .y = hi.y, .z = lo.z},
        {.x = lo.x, .y = lo.y, .z = hi.z}, {.x = hi.x, .y = lo.y, .z = hi.z},
        {.x = hi.x, .y = hi.y, .z = hi.z}, {.x = lo.x, .y = hi.y, .z = hi.z},
    };
    nostd::append(vertices, nostd::create_slice(corner, 8));

    constexpr u32 face[][3] = {
        {0, 2, 1}, {0, 3, 2}, {4, 5, 6}, {4, 6, 7}, {0, 1, 5}, {0, 5, 4},
        {3, 6, 2}, {3, 7, 6}, {0, 4, 7}, {0, 7, 3}, {1, 2, 6}, {1, 6, 5},
    };
    for (const auto& index : face) {
        nostd::append(
            triangles,
            {.x = base + index[0], .y = base + index[1], .z = base + index[2]});
    }
}

struct Area_Metric {
    Coverage coverage;
    f32 total = 0.0f;
};

f32 area_fraction(const Eval& eval, void* user) noexcept {
    auto* metric = static_cast<Area_Metric*>(user);
    return nostd::clamp(
        1.0f - blind_area_metric(eval, &metric->coverage) / metric->total, 0.0f,
        1.0f);
}

s32 evaluate_scene(sim::Scene scene, const Mesh_View& mesh, Pattern* pattern,
                   Surface* surface, nostd::Array<Hit>* hits,
                   nostd::Array<u64>* scratch, nostd::String_View mode) {
    constexpr u32 COLUMNS = 64;
    constexpr u32 ROWS    = 16;
    if (!try_resize(&pattern->directions, COLUMNS * ROWS)) {
        return report_error("pattern", Error::OUT_OF_MEMORY);
    }
    fill_uniform_pattern(2.0f, 0.6f, COLUMNS, ROWS, pattern);

    Lidar lidars[2]             = {};
    lidars[0].pattern           = create_view(*pattern);
    lidars[0].position          = {.x = 1.5f, .y = 1.4f, .z = 1.5f};
    lidars[0].orientation.yaw   = 0.3f;
    lidars[0].orientation.pitch = -0.15f;
    lidars[0].scale             = 1.0f;
    lidars[0].distance          = 30.0f;
    lidars[1]                   = lidars[0];
    lidars[1].position          = {.x = 8.5f, .y = 1.4f, .z = 1.5f};
    lidars[1].orientation.yaw   = -0.3f;

    Mirror mirrors[1]          = {};
    mirrors[0].position        = {.x = 1.2f, .y = 1.4f, .z = 5.0f};
    mirrors[0].orientation.yaw = 1.2f;
    mirrors[0].extent.width    = 1.5f;
    mirrors[0].extent.height   = 1.0f;

    using enum Subject;
    using enum Variable;
    nostd::Static_Array<Target, 5> targets;
    if (mode != "lidar" && mode != "mount") {
        nostd::append(&targets, {.min      = -1.6f,
                                 .max      = 1.6f,
                                 .index    = 0,
                                 .subject  = MIRROR,
                                 .variable = YAW,
                                 .bounded  = true});
        nostd::append(&targets, {.min      = -0.4f,
                                 .max      = 0.4f,
                                 .index    = 0,
                                 .subject  = MIRROR,
                                 .variable = PITCH,
                                 .bounded  = true});
        nostd::append(&targets, {.min      = 0.9f,
                                 .max      = 3.0f,
                                 .index    = 0,
                                 .subject  = MIRROR,
                                 .variable = X,
                                 .bounded  = true});
    }
    if (mode == "lidar" || mode == "joint") {
        nostd::append(&targets, {.min      = 0.6f,
                                 .max      = 3.3f,
                                 .index    = 0,
                                 .subject  = LIDAR,
                                 .variable = X,
                                 .bounded  = true});
        nostd::append(&targets, {.min      = -0.8f,
                                 .max      = 0.8f,
                                 .index    = 0,
                                 .subject  = LIDAR,
                                 .variable = YAW,
                                 .bounded  = true});
    }
    const auto lidar_view  = nostd::create_slice(lidars, 2);
    const auto mirror_view = nostd::create_slice(mirrors, 1);
    const auto target_view = nostd::create_slice(targets.data, targets.size);

    const Grid grid    = {.min   = {.x = -0.25f, .y = -0.25f, .z = -0.25f},
                          .voxel = 0.5f,
                          .dims  = {.x = 22, .y = 8, .z = 22}};
    const auto sampled = surface_voxels({}, mesh, grid);
    if (!is_success(sampled)) {
        return report_error("surface", sampled.error);
    }
    *surface = sampled.value;
    if (nostd::is_empty(surface->voxels)) {
        log::error("No surface voxels");
        return 1;
    }
    f32 total_area = 0.0f;
    for (const f32 area : surface->area) {
        total_area += area;
    }
    nostd::println("surface voxels % area %", surface->voxels.size,
                   nostd::as_fixed(total_area, 3));

    if (!(total_area > 0.0f)) {
        return report_error("target area", Error::INVALID);
    }
    constexpr u8 groups[]   = {0, 0};
    constexpr f32 weights[] = {1.0f};
    Facing_Limit facing{.min_facing =
                            nostd::cos(70.0f * nostd::F32_PI / 180.0f)};
    Area_Metric area = {
        .coverage = {.grid          = grid,
                     .targets       = surface->voxels,
                     .area          = surface->area,
                     .groups        = nostd::create_slice(groups, 2),
                     .group_weights = nostd::create_slice(weights, 1),
                     .accept        = accept_facing,
                     .accept_user   = &facing},
        .total    = total_area};
    Term terms[] = {{.metric = area_fraction, .user = &area, .weight = 1.0f}};

    Problem problem;
    problem.targets     = target_view;
    problem.terms       = nostd::create_slice(terms, 1);
    problem.scene       = scene;
    problem.max_bounces = 1;

    if (!try_resize(hits, sim::get_ray_count(lidar_view)) ||
        !try_resize(scratch, scratch_words(surface->voxels.size, 1))) {
        return report_error("scan buffers", Error::OUT_OF_MEMORY);
    }
    Workspace workspace;
    workspace.problem = &problem;
    workspace.lidars  = lidar_view;
    workspace.mirrors = mirror_view;
    workspace.hits    = *hits;
    workspace.scratch = *scratch;

    const Collision_Mesh obstacles[] = {
        {.mesh = {.vertices  = mesh.vertices,
                  .triangles = nostd::slice(mesh.triangles, 0, 12)}},
        {.mesh  = {.vertices  = mesh.vertices,
                   .triangles = nostd::slice(mesh.triangles, 12, 12)},
         .solid = true},
    };
    constexpr u32 faces[]     = {6, 7};
    const Surface_Mount mount = {
        .obstacle   = 1,
        .faces      = nostd::create_slice(faces, 2),
        .attachment = {.x = 0.0f, .y = -0.08f, .z = 0.0f},
        .u          = 0.35f,
        .v          = 0.25f,
        .sliding    = true};
    const Collider housing = {
        .half_extent = {.x = 0.10f, .y = 0.08f, .z = 0.10f}};
    const Placement_Device devices[] = {
        {.subject = LIDAR, .index = 0, .collider = housing},
        {.subject  = LIDAR,
         .index    = 1,
         .collider = housing,
         .mount    = mode == "mount" ? &mount : nullptr},
    };
    const Placement placement = {
        .devices   = nostd::create_slice(devices, 2),
        .obstacles = nostd::create_slice(obstacles, 2)};
    f32 values[5] = {};
    const auto params =
        nostd::create_slice(values, mode == "mount" ? 3 : targets.size);
    read(target_view, lidar_view, mirror_view,
         nostd::slice(params, 0, targets.size));
    if (mode == "mount") {
        lidars[1].orientation = {};
        values[0]             = 0.25f;
        values[1]             = mount.u;
        values[2]             = mount.v / (1.0f - mount.u);
    }
    Float3x3 lidar_rotations[2]  = {};
    Float3x3 mirror_rotations[1] = {};
    const auto solve             = [&](const Search_Options& options) {
        return optimize_placement(placement, &workspace, params,
                                  nostd::create_slice(lidar_rotations, 2),
                                  nostd::create_slice(mirror_rotations, 1),
                                  options);
    };
    const auto baseline = solve({.evaluations = 1});
    if (!is_success(baseline)) {
        return report_error("initial placement", baseline.error);
    }
    const auto best = solve({});
    if (!is_success(best)) {
        return report_error("optimized placement", best.error);
    }
    const Eval chosen_eval = {.lidars  = lidar_view,
                              .hits    = *hits,
                              .surface = surface,
                              .scratch = *scratch};
    const auto blind       = blind_area_metric(chosen_eval, &area.coverage);
    const auto density     = hit_density_cv_metric(chosen_eval, &area.coverage);

    usize hit_count = 0;
    usize bounced   = 0;
    for (const Hit& hit : *hits) {
        if (!hit.hit) continue;
        ++hit_count;
        if (hit.bounces > 0) ++bounced;
    }

    nostd::println("rays % hits % bounced %", hits->size, hit_count, bounced);
    nostd::println("% coverage % to % percent, gain % percentage points", mode,
                   nostd::as_fixed(100.0f * baseline.value, 2),
                   nostd::as_fixed(100.0f * best.value, 2),
                   nostd::as_fixed(100.0f * (best.value - baseline.value), 2));
    for (usize index = 0; index < targets.size; ++index) {
        const auto& target = targets[index];
        nostd::println("% in [%, %] chose %", to_string(target.variable),
                       target.min, target.max,
                       nostd::as_fixed(params[index], 5));
    }
    if (mode == "mount") {
        nostd::println("mount uses a sliding anchor on two obstacle faces");
    }
    nostd::println("blind area % density cv %", nostd::as_fixed(blind, 3),
                   nostd::as_fixed(density, 4));
    return hit_count == 0 ? 1 : 0;
}

}

int main(int argc, const char* argv[]) {
    const nostd::String_View mode = argc > 1 ? argv[1] : "mirror";
    if (argc > 2 || (mode != "mirror" && mode != "lidar" && mode != "joint" &&
                     mode != "mount")) {
        nostd::println("usage: basic_example [mirror|lidar|joint|mount]");
        return 1;
    }
    const auto instance = sim::create_instance(sim::Backend::EMBREE);
    if (instance.error == argus::Error::UNSUPPORTED) {
        nostd::println("Embree unavailable!");
        return 0;
    }
    if (!argus::is_success(instance)) {
        return report_error("instance", instance.error);
    }
    defer {
        sim::destroy(instance.value);
    };

    nostd::Static_Array<argus::Float3, 16> vertices;
    nostd::Static_Array<argus::Uint3, 24> triangles;
    add_box(&vertices, &triangles, {.x = 0.0f, .y = 0.0f, .z = 0.0f},
            {.x = 10.0f, .y = 3.0f, .z = 10.0f});
    add_box(&vertices, &triangles, {.x = 4.0f, .y = 0.0f, .z = 4.0f},
            {.x = 6.0f, .y = 2.0f, .z = 6.0f});

    const argus::Mesh_View mesh = {.vertices  = vertices,
                                   .triangles = triangles};
    const auto scene            = sim::create_scene(instance.value, mesh);
    if (!argus::is_success(scene)) {
        return report_error("scene", scene.error);
    }
    defer {
        sim::destroy(scene.value);
    };

    auto pattern = argus::create_pattern_with();
    argus::Surface surface;
    const auto allocator          = argus::get_default_allocator();
    nostd::Array<argus::Hit> hits = {.allocator = allocator};
    nostd::Array<u64> scratch     = {.allocator = allocator};
    defer {
        nostd::destroy(&scratch);
        nostd::destroy(&hits);
        argus::destroy(&surface);
        argus::destroy(&pattern);
    };
    const s32 status = evaluate_scene(scene.value, mesh, &pattern, &surface,
                                      &hits, &scratch, mode);
    return status;
}
