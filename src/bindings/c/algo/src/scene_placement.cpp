#ifdef ARGUS_ENABLE_SCENE_PLACEMENT

#include <argus/scene_placement.h>

#include <algo_binding.hpp>
#include <binding.hpp>
#include <scene_config_binding.hpp>
#include <sim_binding.hpp>

#include <argus/scene_config.h>
#include <argus/optimize.h>
#include <argus/placement.h>
#include <argus/sim/instance.h>
#include <argus/types.h>
#include <argus/allocator.hpp>
#include <argus/coverage.hpp>
#include <argus/error.hpp>
#include <argus/placement.hpp>
#include <argus/scene_config.hpp>
#include <argus/scene_placement.hpp>
#include <argus/sim/instance.hpp>
#include <argus/sim/scan.hpp>

#include <nostd/mem/arena.hpp>
#include <nostd/slice.hpp>
#include <nostd/types.hpp>

#include <cstddef>

using namespace argus;
using namespace argus::binding;

struct Argus_Prepared_Scene {
    argus::Prepared_Scene* value = nullptr;
    nostd::Arena arena;
    nostd::Slice<Term> terms;
    Constraint_Context constraint;
    Argus_Search_Options search = {};
};

Argus_Scene_Prepare_Options argus_scene_prepare_options(void) noexcept {
    return {.max_bounces = 1};
}

Argus_Status argus_prepare_scene(
    const Argus_Scene_Config* config, const Argus_Instance* instance,
    const Argus_Scene_Prepare_Options* options,
    Argus_Prepared_Scene** out) noexcept {
    if (out == nullptr) return invalid("Missing prepared scene output!");
    *out = nullptr;
    if (config == nullptr || instance == nullptr) {
        return invalid("Missing scene configuration or instance!");
    }
    auto* prepared = allocate_record<Argus_Prepared_Scene>();
    if (prepared == nullptr) return out_of_memory();
    nostd::init(&prepared->arena, {.backing = MIMALLOC_ALLOCATOR});
    Scene_Prepare_Options native;
    Argus_Status result = ARGUS_OK;
    if (options != nullptr) {
        usize lidar_count = 0;
        for (const auto& device : config->value.devices) {
            lidar_count += device.config.kind == Scene_Device_Kind::LIDAR;
        }
        result =
            make_terms(&prepared->arena, options->terms, options->term_count,
                       &prepared->terms, lidar_count, options->scratch_words);
        prepared->constraint = {options->constraint, options->constraint_user};
        prepared->search.dispatch      = options->dispatch;
        prepared->search.dispatch_user = options->dispatch_user;
        native                         = {
            prepared->terms,
            options->scratch_words,
            options->max_bounces,
            options->constraint == nullptr ? nullptr : placement_constraint,
            &prepared->constraint,
            options->dispatch == nullptr ? nullptr : dispatch_search,
            &prepared->search};
    }
    if (result == ARGUS_OK) {
        const auto created =
            prepare_scene(config->value, instance->value, native);
        result          = status(created.error);
        prepared->value = created.value;
    }
    if (result == ARGUS_OK) {
        *out = prepared;
    } else {
        argus_destroy_prepared_scene(prepared);
    }
    return result;
}

void argus_destroy_prepared_scene(Argus_Prepared_Scene* scene) noexcept {
    if (scene == nullptr) return;
    destroy(scene->value);
    nostd::destroy(&scene->arena);
    free_record(scene);
}

Argus_Status argus_optimize_scene(
    Argus_Prepared_Scene* scene, float* out,
    Argus_Placement_Report* report) noexcept {
    if (scene == nullptr || out == nullptr) {
        return invalid("Missing prepared scene or score output!");
    }
    Placement_Report details;
    const auto result = optimize_scene(scene->value, &details);
    const auto error  = take_metric_failure(scene->terms, status(result.error));
    if (report != nullptr) *report = to_c(details);
    if (error == ARGUS_OK) *out = result.value;
    return error;
}

Argus_Status argus_apply_scene_winner(
    Argus_Scene_Config* config, const Argus_Prepared_Scene* scene) noexcept {
    if (config == nullptr || scene == nullptr) {
        return invalid("Missing scene configuration or winner!");
    }
    return status(apply_scene_winner(&config->value, *scene->value).error);
}

Argus_Status argus_get_scene_geometry(const Argus_Prepared_Scene* scene,
                                           Argus_Float3* vertices,
                                           size_t* vertex_count,
                                           Argus_Uint3* triangles,
                                           size_t* triangle_count) noexcept {
    if (scene == nullptr || vertex_count == nullptr ||
        triangle_count == nullptr) {
        return invalid("Missing scene geometry output!");
    }
    const auto geometry = get_scene_geometry(*scene->value);
    if (vertices == nullptr && triangles == nullptr) {
        *vertex_count   = geometry.vertices.size;
        *triangle_count = geometry.triangles.size;
        return ARGUS_OK;
    }
    if (*vertex_count < geometry.vertices.size ||
        *triangle_count < geometry.triangles.size ||
        !valid_span(vertices, geometry.vertices.size) ||
        !valid_span(triangles, geometry.triangles.size)) {
        return invalid("Geometry output arrays are too short!");
    }
    copy_to_c(vertices, geometry.vertices);
    copy_to_c(triangles, geometry.triangles);
    *vertex_count   = geometry.vertices.size;
    *triangle_count = geometry.triangles.size;
    return ARGUS_OK;
}

Argus_Status argus_get_scene_winner(
    const Argus_Prepared_Scene* scene, Argus_Lidar* lidars, size_t* lidar_count,
    Argus_Mirror* mirrors, size_t* mirror_count, Argus_Float3* directions,
    size_t* direction_count, Argus_Rotation* lidar_rotations,
    Argus_Rotation* mirror_rotations) noexcept {
    if (scene == nullptr || lidar_count == nullptr || mirror_count == nullptr ||
        direction_count == nullptr) {
        return invalid("Missing scene winner output!");
    }
    const auto poses   = get_scene_winner(*scene->value);
    const auto samples = sim::get_ray_count(poses.lidars);
    if (lidars == nullptr && mirrors == nullptr && directions == nullptr) {
        *lidar_count     = poses.lidars.size;
        *mirror_count    = poses.mirrors.size;
        *direction_count = samples;
        return ARGUS_OK;
    }
    if (*lidar_count != poses.lidars.size ||
        *mirror_count != poses.mirrors.size || *direction_count < samples ||
        !valid_span(lidars, *lidar_count) ||
        !valid_span(mirrors, *mirror_count) ||
        !valid_span(directions, samples)) {
        return invalid("Incorrect scene winner output sizes!");
    }
    usize offset = 0;
    for (usize i = 0; i < poses.lidars.size; ++i) {
        const auto& lidar = poses.lidars[i];
        auto* const samples_out =
            directions == nullptr ? nullptr : directions + offset;
        copy_to_c(samples_out, lidar.pattern.directions);
        lidars[i] = {samples_out,          lidar.pattern.directions.size,
                     to_c(lidar.position), to_c(lidar.orientation),
                     lidar.scale,          lidar.distance};
        offset += lidar.pattern.directions.size;
    }
    copy_to_c(mirrors, poses.mirrors);
    if (lidar_rotations != nullptr) {
        copy_to_c(lidar_rotations, poses.lidar_rotations);
    }
    if (mirror_rotations != nullptr) {
        copy_to_c(mirror_rotations, poses.mirror_rotations);
    }
    *direction_count = samples;
    return ARGUS_OK;
}

#endif
