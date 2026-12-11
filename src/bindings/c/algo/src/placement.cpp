#ifdef ARGUS_ENABLE_SIM

#include <argus/placement.h>

#include <algo_binding.hpp>
#include <binding.hpp>
#include <sim_binding.hpp>
#include <validation.hpp>

#include <argus/optimize.h>
#include <argus/target.h>
#include <argus/types.h>
#include <argus/workspace.h>
#include <argus/allocator.hpp>
#include <argus/coverage.hpp>
#include <argus/error.hpp>
#include <argus/lidar.hpp>
#include <argus/math.hpp>
#include <argus/mirror.hpp>
#include <argus/optimize.hpp>
#include <argus/placement.hpp>
#include <argus/sim/scan.hpp>
#include <argus/sim/scene/scene.hpp>
#include <argus/target.hpp>
#include <argus/types.hpp>
#include <argus/workspace.hpp>

#include <nostd/math.hpp>
#include <nostd/mem/arena.hpp>
#include <nostd/slice.hpp>
#include <nostd/types.hpp>

#include <cstddef>
#include <cstdint>

namespace argus::binding {

auto placement_constraint(const Placement_Poses& poses, void* opaque) noexcept
    -> Result<bool> {
    const auto& context = *static_cast<const Constraint_Context*>(opaque);
    nostd::Arena arena;
    nostd::init(&arena, {.backing = MIMALLOC_ALLOCATOR});
    nostd::Slice<Argus_Lidar> lidars;
    nostd::Slice<Argus_Mirror> mirrors;
    nostd::Slice<Argus_Rotation> lidar_frames, mirror_frames;
    auto result = copy_device_views(&arena, poses.lidars, &lidars);
    if (result == ARGUS_OK &&
        (!make_slice(&arena, poses.mirrors.size, &mirrors) ||
         !make_slice(&arena, poses.lidar_rotations.size, &lidar_frames) ||
         !make_slice(&arena, poses.mirror_rotations.size, &mirror_frames))) {
        result = out_of_memory();
    }
    bool feasible = false;
    if (result == ARGUS_OK) {
        copy_to_c(mirrors.data, poses.mirrors);
        copy_to_c(lidar_frames.data, poses.lidar_rotations);
        copy_to_c(mirror_frames.data, poses.mirror_rotations);
        result = context.callback(context.user, lidars.data, lidars.size,
                                  mirrors.data, mirrors.size, lidar_frames.data,
                                  mirror_frames.data, &feasible);
    }
    nostd::destroy(&arena);
    return {.value = feasible,
            .error = callback_error(result, "Placement constraint failed")};
}

Argus_Placement_Report to_c(Placement_Report value) noexcept {
    return {value.evaluations,
            value.feasible,
            value.collision_rejections,
            value.verification_scans,
            status(value.trace_error),
            static_cast<uint8_t>(value.violation),
            value.device,
            value.other};
}

}

using namespace argus;
using namespace argus::binding;

namespace {

struct Workspace_Input {
    nostd::Arena arena;
    Lidar_Input sensors = {};
    Problem problem;
    Workspace workspace;
    nostd::Slice<Float3x3> lidar_frames, mirror_frames;
};

Argus_Status make_workspace(Workspace_Input* input, const Argus_Problem* config,
                            const Argus_Lidar* lidars, usize lidar_count,
                            const Argus_Mirror* mirrors,
                            usize mirror_count) noexcept {
    nostd::init(&input->arena, {.backing = MIMALLOC_ALLOCATOR});
    if (config == nullptr || mirror_count > nostd::U16_MAX) {
        return invalid("Invalid problem or mirror count!");
    }
    const auto scene = get_native_scene(config->scene);
    if (!sim::is_valid(scene)) return invalid("Missing problem scene!");
    auto result = copy_lidars(&input->sensors, lidars, lidar_count);
    if (result != ARGUS_OK) return result;
    nostd::Slice<Mirror> reflectors;
    result = convert(&input->arena, mirrors, mirror_count, &reflectors);
    if (result != ARGUS_OK) return result;
    nostd::Slice<Target> targets;
    result =
        convert(&input->arena, config->targets, config->target_count, &targets);
    if (result != ARGUS_OK) return result;
    result = status(validate(targets, input->sensors.lidars, reflectors).error);
    if (result != ARGUS_OK) return result;
    nostd::Slice<Term> terms;
    result = make_terms(&input->arena, config->terms, config->term_count,
                        &terms, lidar_count, config->scratch_words);
    if (result != ARGUS_OK) return result;
    nostd::Slice<Hit> hits;
    nostd::Slice<u64> scratch;
    if (!make_slice(&input->arena, input->sensors.directions.size, &hits) ||
        !make_slice(&input->arena, config->scratch_words, &scratch) ||
        !make_slice(&input->arena, lidar_count, &input->lidar_frames) ||
        !make_slice(&input->arena, mirror_count, &input->mirror_frames)) {
        return out_of_memory();
    }
    input->problem   = {targets, terms, scene, config->max_bounces};
    input->workspace = {&input->problem, input->sensors.lidars, reflectors,
                        hits, scratch};
    return ARGUS_OK;
}

void destroy(Workspace_Input* input) noexcept {
    destroy(&input->sensors);
    nostd::destroy(&input->arena);
}

Argus_Status convert_collision(nostd::Arena* arena,
                               const Argus_Collision_Mesh& input,
                               Collision_Mesh* out) noexcept {
    nostd::Slice<Float3> vertices;
    nostd::Slice<Uint3> triangles;
    auto result =
        convert(arena, input.mesh.vertices, input.mesh.vertex_count, &vertices);
    if (result == ARGUS_OK) {
        result = convert(arena, input.mesh.triangles, input.mesh.triangle_count,
                         &triangles);
    }
    if (result != ARGUS_OK) return result;
    for (const auto& vertex : vertices) {
        if (!finite(vertex)) {
            return invalid("Collision vertices must be finite!");
        }
    }
    for (const auto& triangle : triangles) {
        if (triangle.x >= vertices.size || triangle.y >= vertices.size ||
            triangle.z >= vertices.size) {
            return invalid("Invalid collision triangle!");
        }
    }
    *out = {{vertices, triangles}, input.solid};
    return ARGUS_OK;
}

Argus_Status convert_device(nostd::Arena* arena,
                            const Argus_Placement_Device& source,
                            Placement_Device* out) noexcept {
    if (source.subject > ARGUS_MIRROR || source.collider.kind > ARGUS_MESH) {
        return invalid("Invalid placement subject or collider!");
    }
    auto& collider       = out->collider;
    collider.kind        = static_cast<Collider_Kind>(source.collider.kind);
    collider.center      = from_c(source.collider.center);
    collider.half_extent = from_c(source.collider.half_extent);
    collider.radius      = source.collider.radius;
    auto result =
        convert_collision(arena, source.collider.geometry, &collider.geometry);
    if (result != ARGUS_OK) return result;
    out->subject = static_cast<Subject>(source.subject);
    out->index   = source.index;
    if (source.mount != nullptr) {
        const auto& mount = *source.mount;
        if (!valid_span(mount.faces, mount.face_count)) {
            return invalid("Missing mount faces!");
        }
        nostd::Slice<Surface_Mount> storage;
        if (!make_slice(arena, 1, &storage)) return out_of_memory();
        auto& value      = storage[0];
        value.obstacle   = mount.obstacle;
        value.faces      = {mount.faces, mount.face_count};
        value.attachment = from_c(mount.attachment);
        for (usize i = 0; i < 3; ++i) {
            value.origin_bounds[i] = from_c(mount.origin_bounds[i]);
            value.limit_origin[i]  = mount.limit_origin[i];
        }
        value.u       = mount.u;
        value.v       = mount.v;
        value.sliding = mount.sliding;
        value.align   = mount.align;
        out->mount    = &value;
    }
    return ARGUS_OK;
}

Argus_Status make_setup(nostd::Arena* arena, const Argus_Placement_Setup* input,
                        Placement_Setup* setup,
                        Constraint_Context* context) noexcept {
    if (input == nullptr ||
        !valid_span(input->settings, input->setting_count) ||
        !valid_span(input->obstacles, input->obstacle_count)) {
        return invalid("Invalid placement setup!");
    }
    nostd::Slice<Collision_Mesh> obstacles;
    nostd::Slice<Placement_Setting> settings;
    if (!make_slice(arena, input->obstacle_count, &obstacles) ||
        !make_slice(arena, input->setting_count, &settings)) {
        return out_of_memory();
    }
    for (usize i = 0; i < obstacles.size; ++i) {
        const auto result =
            convert_collision(arena, input->obstacles[i], &obstacles[i]);
        if (result != ARGUS_OK) return result;
    }
    for (usize i = 0; i < settings.size; ++i) {
        const auto& item = input->settings[i];
        auto result = convert_device(arena, item.device, &settings[i].device);
        if (result != ARGUS_OK) return result;
        if (!valid_span(item.limits, item.limit_count)) {
            return invalid("Missing placement limits!");
        }
        nostd::Slice<Placement_Limit> limits;
        if (!make_slice(arena, item.limit_count, &limits))
            return out_of_memory();
        for (usize j = 0; j < limits.size; ++j) {
            if (item.limits[j].variable > ARGUS_HEIGHT) {
                return invalid("Invalid placement limit!");
            }
            limits[j] = {static_cast<Variable>(item.limits[j].variable),
                         from_c(item.limits[j].bound)};
        }
        settings[i].limits       = limits;
        settings[i].initial_face = item.initial_face;
    }
    *context = {input->constraint, input->user};
    *setup   = {settings, obstacles,
                input->constraint == nullptr ? nullptr : placement_constraint,
                context, input->check_collisions};
    return ARGUS_OK;
}

void copy_placement(const Workspace_Input& input, Argus_Lidar* lidars,
                    Argus_Mirror* mirrors, Argus_Rotation* lidar_frames,
                    Argus_Rotation* mirror_frames) noexcept {
    copy_devices(lidars, input.workspace.lidars, mirrors,
                 input.workspace.mirrors);
    if (lidar_frames != nullptr) copy_to_c(lidar_frames, input.lidar_frames);
    if (mirror_frames != nullptr) copy_to_c(mirror_frames, input.mirror_frames);
}

}

Argus_Placement_Setup argus_placement_setup(void) noexcept {
    return {.check_collisions = true};
}

Argus_Surface_Mount argus_surface_mount(void) noexcept {
    return {.align = true};
}

Argus_Status argus_evaluate(const Argus_Problem* problem,
                                 const float* params, Argus_Lidar* lidars,
                                 size_t lidar_count, Argus_Mirror* mirrors,
                                 size_t mirror_count, Argus_Hit* hits,
                                 size_t hit_count, float* out) noexcept {
    if (out == nullptr || problem == nullptr ||
        !valid_span(params, problem->target_count) ||
        !valid_span(hits, hit_count)) {
        return invalid("Missing problem, parameters, or evaluation output!");
    }
    Workspace_Input input;
    auto result = make_workspace(&input, problem, lidars, lidar_count, mirrors,
                                 mirror_count);
    if (result == ARGUS_OK && hit_count != input.workspace.hits.size) {
        result = invalid("Incorrect evaluation hit count!");
    }
    if (result == ARGUS_OK) {
        auto& work = input.workspace;
        apply(input.problem.targets, work.lidars, work.mirrors,
              {params, problem->target_count});
        result = status(sim::cast(input.problem.scene, work.lidars,
                                  work.mirrors, problem->max_bounces, work.hits)
                            .error);
        if (result == ARGUS_OK) {
            const Eval eval{work.lidars, work.hits, nullptr, work.scratch};
            const auto value = score(input.problem.terms, eval);
            result = take_metric_failure(input.problem.terms, ARGUS_OK);
            if (result == ARGUS_OK && !nostd::isfinite(value)) {
                result = invalid("Expected a finite metric score!");
            }
            if (result == ARGUS_OK) {
                *out = value;
                copy_devices(lidars, work.lidars, mirrors, work.mirrors);
                copy_to_c(hits, work.hits);
            }
        }
    }
    destroy(&input);
    return result;
}

Argus_Status argus_preview_placement(
    const Argus_Placement_Setup* setup, const Argus_Problem* problem,
    Argus_Lidar* lidars, size_t lidar_count, Argus_Mirror* mirrors,
    size_t mirror_count, Argus_Rotation* lidar_rotations,
    Argus_Rotation* mirror_rotations, Argus_Candidate_Score* out,
    Argus_Placement_Report* report) noexcept {
    if (out == nullptr) return invalid("Missing candidate output");
    Workspace_Input input;
    Placement_Setup native;
    Constraint_Context context;
    auto result = make_workspace(&input, problem, lidars, lidar_count, mirrors,
                                 mirror_count);
    if (result == ARGUS_OK) {
        result = make_setup(&input.arena, setup, &native, &context);
    }
    if (result == ARGUS_OK) {
        Placement_Report details;
        const auto candidate =
            preview_placement(native, &input.workspace, input.lidar_frames,
                              input.mirror_frames, &details);
        result =
            take_metric_failure(input.problem.terms, status(candidate.error));
        if (report != nullptr) *report = to_c(details);
        if (result == ARGUS_OK) {
            *out = {candidate.value.value, candidate.value.feasible};
            if (candidate.value.feasible) {
                copy_placement(input, lidars, mirrors, lidar_rotations,
                               mirror_rotations);
            }
        }
    }
    destroy(&input);
    return result;
}

Argus_Status argus_optimize_placement(
    const Argus_Placement_Setup* setup, const Argus_Problem* problem,
    Argus_Lidar* lidars, size_t lidar_count, Argus_Mirror* mirrors,
    size_t mirror_count, Argus_Rotation* lidar_rotations,
    Argus_Rotation* mirror_rotations, const Argus_Search_Options* options,
    float* out, Argus_Placement_Report* report,
    Argus_Placement_Anchor* anchors) noexcept {
    if (out == nullptr) return invalid("Missing placement score output");
    Search_Options search{.method = Search_Method::HYBRID};
    auto result = search_options(options, &search);
    if (result != ARGUS_OK) return result;
    Workspace_Input input;
    Placement_Setup native;
    Constraint_Context context;
    result = make_workspace(&input, problem, lidars, lidar_count, mirrors,
                            mirror_count);
    if (result == ARGUS_OK) {
        result = make_setup(&input.arena, setup, &native, &context);
    }
    if (result == ARGUS_OK) {
        nostd::Slice<Placement_Anchor> outputs;
        if (anchors != nullptr &&
            !make_slice(&input.arena, native.settings.size, &outputs)) {
            result = out_of_memory();
        } else {
            Placement_Report details;
            const auto solution = optimize_placement(
                native, &input.workspace, input.lidar_frames,
                input.mirror_frames, search, &details, outputs);
            result = take_metric_failure(input.problem.terms,
                                         status(solution.error));
            if (report != nullptr) *report = to_c(details);
            if (result == ARGUS_OK) {
                *out = solution.value;
                copy_placement(input, lidars, mirrors, lidar_rotations,
                               mirror_rotations);
                for (usize i = 0; i < outputs.size; ++i) {
                    const auto& anchor = outputs[i];
                    anchors[i]         = {anchor.triangle, anchor.u, anchor.v,
                                          anchor.mounted};
                }
            }
        }
    }
    destroy(&input);
    return result;
}

Argus_Status argus_optimize_placement_params(
    const Argus_Placement_Setup* setup, const Argus_Problem* problem,
    Argus_Lidar* lidars, size_t lidar_count, Argus_Mirror* mirrors,
    size_t mirror_count, float* params, size_t param_count,
    Argus_Rotation* lidar_rotations, Argus_Rotation* mirror_rotations,
    const Argus_Search_Options* options, float* out) noexcept {
    if (out == nullptr || !valid_span(params, param_count))
        return invalid("Missing placement parameters or output");
    Search_Options search{};
    auto result = search_options(options, &search);
    if (result != ARGUS_OK) return result;
    Workspace_Input input;
    Placement_Setup native;
    Constraint_Context context;
    result = make_workspace(&input, problem, lidars, lidar_count, mirrors,
                            mirror_count);
    if (result == ARGUS_OK) {
        result = make_setup(&input.arena, setup, &native, &context);
    }
    if (result == ARGUS_OK) {
        nostd::Slice<Placement_Device> devices;
        if (!make_slice(&input.arena, native.settings.size, &devices)) {
            result = out_of_memory();
        } else {
            for (usize i = 0; i < devices.size; ++i) {
                devices[i] = native.settings[i].device;
            }
            const Placement placement{devices, native.obstacles,
                                      native.constraint, native.user,
                                      native.check_collisions};
            const auto solution = optimize_placement(
                placement, &input.workspace, {params, param_count},
                input.lidar_frames, input.mirror_frames, search);
            result = take_metric_failure(input.problem.terms,
                                         status(solution.error));
            if (result == ARGUS_OK) {
                *out = solution.value;
                copy_placement(input, lidars, mirrors, lidar_rotations,
                               mirror_rotations);
            }
        }
    }
    destroy(&input);
    return result;
}

#endif
