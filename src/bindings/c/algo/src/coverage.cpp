#include <argus/coverage.h>

#include <algo_binding.hpp>
#include <binding.hpp>
#include <validation.hpp>

#include <argus/types.h>
#include <argus/allocator.hpp>
#include <argus/coverage.hpp>
#include <argus/error.hpp>
#include <argus/lidar.hpp>
#include <argus/types.hpp>

#include <nostd/atomic.hpp>
#include <nostd/checked.hpp>
#include <nostd/math.hpp>
#include <nostd/mem/arena.hpp>
#include <nostd/slice.hpp>
#include <nostd/types.hpp>

#include <cstddef>
#include <cstdint>

struct Argus_Surface {
    argus::Surface value;
};

namespace argus::binding {

Argus_Status copy_device_views(nostd::Arena* arena,
                               nostd::Slice<const Lidar> lidars,
                               nostd::Slice<Argus_Lidar>* out) noexcept {
    if (!make_slice(arena, lidars.size, out)) return out_of_memory();
    for (usize i = 0; i < lidars.size; ++i) {
        const auto& sensor = lidars[i];
        const usize count  = sensor.pattern.directions.size;
        nostd::Slice<Argus_Float3> directions{};
        if (!make_slice(arena, count, &directions)) return out_of_memory();
        copy_to_c(directions.data, sensor.pattern.directions);
        (*out)[i] = {directions.data,       count,
                     to_c(sensor.position), to_c(sensor.orientation),
                     sensor.scale,          sensor.distance};
    }
    return ARGUS_OK;
}

namespace {

Grid from_c_grid(Argus_Grid value) noexcept {
    return {binding::from_c(value.min), value.voxel,
            binding::from_c(value.dims)};
}

bool valid_grid(Argus_Grid grid) noexcept {
    if (!finite(from_c(grid.min)) || !nostd::isfinite(grid.voxel) ||
        grid.voxel <= 0.0f) {
        return false;
    }
    const auto dims = grid.dims;
    if (dims.x == 0 || dims.y == 0 || dims.z == 0) return true;
    u32 plane = 0, volume = 0;
    return nostd::try_multiply(&plane, dims.x, dims.y) &&
           nostd::try_multiply(&volume, plane, dims.z);
}

struct Eval_View {
    nostd::Arena arena;
    Argus_Eval value      = {};
    Argus_Surface surface = {};
};

Argus_Status make_eval_view(Eval_View* view, const Eval& eval) noexcept {
    nostd::init(&view->arena, {.backing = MIMALLOC_ALLOCATOR});
    nostd::Slice<Argus_Lidar> lidars;
    auto result = copy_device_views(&view->arena, eval.lidars, &lidars);
    if (result != ARGUS_OK) return result;
    nostd::Slice<Argus_Hit> hits;
    if (!make_slice(&view->arena, eval.hits.size, &hits)) {
        return out_of_memory();
    }
    copy_to_c(hits.data, eval.hits);
    if (eval.surface != nullptr) view->surface.value = *eval.surface;
    view->value = {lidars.data,
                   lidars.size,
                   hits.data,
                   hits.size,
                   eval.surface == nullptr ? nullptr : &view->surface,
                   eval.scratch.data,
                   eval.scratch.size};
    return ARGUS_OK;
}

struct Coverage_Context {
    const Argus_Coverage* config;
    Argus_Status failure = ARGUS_OK;
};

bool accept_hit(const Hit& hit, void* user) noexcept {
    auto& context = *static_cast<Coverage_Context*>(user);
    if (context.failure != ARGUS_OK) return false;
    const auto& config = *context.config;
    const auto value   = to_c(hit);
    bool accepted      = false;
    context.failure    = config.accept(config.accept_user, &value, &accepted);
    return accepted && context.failure == ARGUS_OK;
}

void combine_hits(const Eval& eval, const Coverage& coverage,
                  nostd::Slice<u64> masks,
                  nostd::Slice<f32> fractions) noexcept {
    auto* context = static_cast<Coverage_Context*>(coverage.combine_user);
    Eval_View view{};
    context->failure = make_eval_view(&view, eval);
    if (context->failure == ARGUS_OK) {
        const auto& config = *context->config;
        context->failure =
            config.combine(config.combine_user, &view.value, masks.data,
                           masks.size, fractions.data, fractions.size);
    }
    nostd::destroy(&view.arena);
}

Coverage native_coverage(const Argus_Coverage& value,
                         Coverage_Context* state) noexcept {
    return {from_c_grid(value.grid),
            {value.targets, value.target_count},
            {value.area, value.area_count},
            {value.groups, value.group_count},
            {value.group_weights, value.weight_count},
            value.accept == nullptr ? nullptr : accept_hit,
            state,
            value.combine == nullptr ? nullptr : combine_hits,
            state};
}

Argus_Status validate_coverage(const Argus_Coverage* value, usize lidars,
                               usize scratch_size,
                               Argus_Metric metric) noexcept {
    if (value == nullptr || !valid_span(value->targets, value->target_count) ||
        !valid_span(value->area, value->area_count) ||
        !valid_span(value->groups, value->group_count) ||
        !valid_span(value->group_weights, value->weight_count) ||
        !valid_grid(value->grid) || value->weight_count > 256u ||
        (metric != ARGUS_HIT_DENSITY_CV && value->group_count != lidars) ||
        (metric == ARGUS_BLIND_AREA &&
         value->target_count != value->area_count)) {
        return invalid("Invalid coverage configuration!");
    }
    for (usize i = 0; i < value->group_count; ++i) {
        if (value->groups[i] >= value->weight_count) {
            return invalid("Invalid lidar group!");
        }
    }
    for (usize i = 1; i < value->target_count; ++i) {
        if (value->targets[i - 1] >= value->targets[i]) {
            return invalid("Expected sorted unique voxel IDs!");
        }
    }
    if (metric != ARGUS_HIT_DENSITY_CV) {
        usize words = 0;
        auto result = argus_scratch_words(value->target_count,
                                               value->weight_count, &words);
        if (result != ARGUS_OK) return result;
        if (scratch_size < words) {
            return invalid("Insufficient coverage scratch!");
        }
    }
    return ARGUS_OK;
}

struct Metric_Context {
    const Argus_Term* term;
    Argus_Status failure = ARGUS_OK;
};

f32 metric_failure(Metric_Context* context, Argus_Status result) noexcept {
    auto expected = static_cast<Argus_Status>(ARGUS_OK);
    auto error    = status(callback_error(result, "Metric callback failed"));
    (void)nostd::atomic_compare_exchange(&context->failure, &expected, error,
                                         nostd::Memory_Order::RELAXED,
                                         nostd::Memory_Order::RELAXED);
    return nostd::F32_NAN;
}

}

Argus_Status take_metric_failure(nostd::Slice<const Term> terms,
                                 Argus_Status fallback) noexcept {
    // Evaluation lanes are joined before reading the callback failures.
    for (const auto& term : terms) {
        auto* context = static_cast<Metric_Context*>(term.user);
        if (context->failure == ARGUS_OK) continue;
        if (fallback == ARGUS_OK || fallback == ARGUS_INVALID) {
            fallback = context->failure;
        }
        context->failure = ARGUS_OK;
    }
    return fallback;
}

namespace {

f32 metric_bridge(const Eval& eval, void* opaque) noexcept {
    auto* state      = static_cast<Metric_Context*>(opaque);
    const auto& term = *state->term;
    if (term.metric == ARGUS_CUSTOM_METRIC) {
        Eval_View view{};
        auto result = make_eval_view(&view, eval);
        float score = 0.0f;
        if (result == ARGUS_OK) {
            result = term.callback(term.user, &view.value, &score);
        }
        nostd::destroy(&view.arena);
        if (result == ARGUS_OK) return score;
        return metric_failure(state, result);
    }

    Coverage_Context context{term.coverage};
    auto coverage = native_coverage(*term.coverage, &context);
    auto input    = eval;
    if (term.metric != ARGUS_HIT_DENSITY_CV) {
        input.scratch.size =
            scratch_words(coverage.targets.size, coverage.group_weights.size);
    }
    float score = 0.0f;
    switch (term.metric) {
        case ARGUS_COVERAGE:
            score = coverage_metric(input, &coverage);
            break;
        case ARGUS_BLIND_AREA:
            score = blind_area_metric(input, &coverage);
            break;
        case ARGUS_HIT_DENSITY_CV:
            score = hit_density_cv_metric(input, &coverage);
            break;
        default:
            break;
    }
    if (context.failure == ARGUS_OK) return score;
    return metric_failure(state, context.failure);
}

}

Argus_Status make_terms(nostd::Arena* arena, const Argus_Term* terms,
                        usize count, nostd::Slice<Term>* out, usize lidars,
                        usize scratch) noexcept {
    if (!valid_span(terms, count)) return invalid("Missing score terms!");
    nostd::Slice<Metric_Context> contexts;
    if (!make_slice(arena, count, out) || !make_slice(arena, count, &contexts))
        return out_of_memory();
    for (usize i = 0; i < count; ++i) {
        const auto& term = terms[i];
        if (!nostd::isfinite(term.weight) ||
            term.metric > ARGUS_CUSTOM_METRIC) {
            return invalid("Invalid metric or weight!");
        }
        if (term.metric == ARGUS_CUSTOM_METRIC) {
            if (term.callback == nullptr) {
                return invalid("Missing metric callback!");
            }
        } else {
            const auto result =
                validate_coverage(term.coverage, lidars, scratch, term.metric);
            if (result != ARGUS_OK) return result;
        }
        contexts[i].term = &term;
        (*out)[i]        = {metric_bridge, &contexts[i], term.weight};
    }
    return ARGUS_OK;
}

namespace {

struct Eval_Input {
    Lidar_Input sensors;
    nostd::Arena arena;
    Eval value;
};

Argus_Status make_eval(Eval_Input* out, const Argus_Eval* eval) noexcept {
    nostd::init(&out->arena, {.backing = MIMALLOC_ALLOCATOR});
    if (eval == nullptr || !valid_span(eval->scratch, eval->scratch_words)) {
        return invalid("Missing evaluation or scratch storage!");
    }
    auto result = copy_lidars(&out->sensors, eval->lidars, eval->lidar_count);
    if (result != ARGUS_OK) return result;
    if (eval->hit_count != out->sensors.directions.size) {
        return invalid("Hit count must equal the number of lidar rays!");
    }
    nostd::Slice<Hit> hits;
    result = convert(&out->arena, eval->hits, eval->hit_count, &hits);
    if (result != ARGUS_OK) return result;
    out->value = {out->sensors.lidars,
                  hits,
                  eval->surface == nullptr ? nullptr : &eval->surface->value,
                  {eval->scratch, eval->scratch_words}};
    return ARGUS_OK;
}

void destroy(Eval_Input* input) noexcept {
    destroy(&input->sensors);
    nostd::destroy(&input->arena);
}

}

}

using namespace argus;
using namespace argus::binding;

Argus_Status argus_try_get_voxel_id(Argus_Grid grid, Argus_Float3 point,
                                         Argus_Float3 normal, uint32_t* id,
                                         bool* exists) noexcept {
    if (id == nullptr || exists == nullptr || !valid_grid(grid)) {
        return invalid("Invalid voxel grid or missing output!");
    }
    const auto result =
        try_get_voxel_id(from_c_grid(grid), from_c(point), from_c(normal));
    *id     = result.id;
    *exists = result.exists;
    return ARGUS_OK;
}

Argus_Status argus_surface_voxels(Argus_Mesh_View mesh, Argus_Grid grid,
                                       Argus_Surface** out) noexcept {
    if (out == nullptr) return invalid("Missing surface output!");
    *out = nullptr;
    Mesh native;
    auto result = copy_mesh(&native, mesh);
    if (result == ARGUS_OK) {
        auto surface = surface_voxels({MIMALLOC_ALLOCATOR}, create_view(native),
                                      from_c_grid(grid));
        result       = status(surface.error);
        if (is_success(surface)) {
            *out = allocate_record<Argus_Surface>();
            if (*out != nullptr)
                (*out)->value = surface.value;
            else {
                destroy(&surface.value);
                result = out_of_memory();
            }
        }
    }
    destroy(&native);
    return result;
}

void argus_destroy_surface(Argus_Surface* surface) noexcept {
    if (surface == nullptr) return;
    destroy(&surface->value);
    free_record(surface);
}

size_t argus_get_surface(const Argus_Surface* surface,
                              const uint32_t** voxels,
                              const float** area) noexcept {
    if (voxels != nullptr) {
        *voxels = surface == nullptr ? nullptr : surface->value.voxels.data;
    }
    if (area != nullptr) {
        *area = surface == nullptr ? nullptr : surface->value.area.data;
    }
    return surface == nullptr ? 0 : surface->value.voxels.size;
}

Argus_Status argus_scratch_words(size_t targets, size_t groups,
                                      size_t* out) noexcept {
    if (out == nullptr) return invalid("Missing scratch word output!");
    const auto rows = groups / 64u + (groups % 64u != 0);
    if (rows != 0 && targets > nostd::USIZE_MAX / rows) {
        return invalid("Coverage scratch size overflow!");
    }
    *out = targets * rows;
    return ARGUS_OK;
}

Argus_Status argus_combine_union(const Argus_Eval* eval,
                                      const Argus_Coverage* coverage,
                                      uint64_t* masks, size_t mask_count,
                                      float* fractions,
                                      size_t fraction_count) noexcept {
    if (eval == nullptr || coverage == nullptr ||
        fraction_count != coverage->weight_count ||
        !valid_span(masks, mask_count) ||
        !valid_span(fractions, fraction_count)) {
        return invalid("Incorrect coverage output sizes!");
    }
    auto result = validate_coverage(coverage, eval->lidar_count, mask_count,
                                    ARGUS_COVERAGE);
    if (result != ARGUS_OK) return result;
    if (mask_count !=
        scratch_words(coverage->target_count, coverage->weight_count)) {
        return invalid("Incorrect coverage mask size!");
    }
    Eval_Input input;
    result = make_eval(&input, eval);
    if (result == ARGUS_OK) {
        Coverage_Context context{coverage};
        const auto native = native_coverage(*coverage, &context);
        combine_union(input.value, native, {masks, mask_count},
                      {fractions, fraction_count});
        result =
            status(callback_error(context.failure, "Coverage filter failed!"));
    }
    destroy(&input);
    return result;
}

Argus_Status argus_score(const Argus_Term* terms, size_t term_count,
                              const Argus_Eval* eval, float* out) noexcept {
    if (out == nullptr) return invalid("Missing score output!");
    Eval_Input input;
    auto result = make_eval(&input, eval);
    if (result == ARGUS_OK) {
        nostd::Slice<Term> native;
        result = make_terms(&input.arena, terms, term_count, &native,
                            eval->lidar_count, eval->scratch_words);
        if (result == ARGUS_OK) {
            const auto value = score(native, input.value);
            result           = take_metric_failure(native, ARGUS_OK);
            if (result == ARGUS_OK) {
                if (nostd::isfinite(value))
                    *out = value;
                else
                    result = invalid("Expected a finite metric score!");
            }
        }
    }
    destroy(&input);
    return result;
}
