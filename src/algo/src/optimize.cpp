#include <argus/optimize.hpp>

#include <argus/allocator.hpp>
#include <argus/bound.hpp>
#include <argus/detail/nostd_types.hpp>
#include <argus/detail/search_pool.hpp>
#include <argus/error.hpp>
#include <argus/workspace.hpp>

#include <nostd/assert.hpp>
#include <nostd/checked.hpp>
#include <nostd/defer.hpp>
#include <nostd/math.hpp>
#include <nostd/mem/allocator.hpp>
#include <nostd/random.hpp>
#include <nostd/slice.hpp>

namespace argus {

namespace {

template <typename Score>
struct Batch {
    const Score* score;
    nostd::Slice<f32> vectors;
    nostd::Slice<Result<Candidate_Score>> results;
    usize dimension;
};

template <typename Score>
auto score_batch(const Score& score, nostd::Slice<f32> vectors,
                 nostd::Slice<Result<Candidate_Score>> results, usize dimension,
                 const Search_Options& options) noexcept -> Error {
    Batch<Score> batch{&score, vectors, results, dimension};
    const auto job = [](void* context, usize index) noexcept {
        const auto& batch = *static_cast<const Batch<Score>*>(context);
        batch.results[index] =
            (*batch.score)(nostd::slice(batch.vectors, index * batch.dimension,
                                        batch.dimension),
                           index);
    };
    if (results.size == 1) {
        job(&batch, 0);
        return Error::NONE;
    }
    const auto error =
        options.dispatch(options.dispatch_user, results.size, job, &batch);
    if (error != Error::NONE) {
        return fail(error, "Candidate dispatch failed!");
    }
    return Error::NONE;
}

template <typename Score>
auto search(nostd::Slice<const Bound> bounds, Score score,
            nostd::Slice<f32> params, usize workspace_count,
            Search_Options options) noexcept -> Result<f32> {
    NOSTD_ASSERT(params.size == bounds.size);
    const bool adaptive = options.method == Search_Method::ADAPTIVE_HYBRID;
    const bool hybrid   = adaptive || options.method == Search_Method::HYBRID;
    if ((options.method != Search_Method::DIFFERENTIAL_EVOLUTION && !hybrid &&
         options.method != Search_Method::RANDOM) ||
        (options.bins.size != 0 && options.bins.size != bounds.size) ||
        options.concurrency == 0 || options.evaluations == 0 ||
        !nostd::isfinite(options.mutation) || options.mutation <= 0.0f ||
        options.mutation > 2.0f || !nostd::isfinite(options.crossover) ||
        options.crossover < 0.0f || options.crossover > 1.0f ||
        options.population < 4) {
        return {.error = fail(Error::INVALID, "Invalid search options!")};
    }

    usize free_count = 0;
    for (usize index = 0; index < bounds.size; ++index) {
        const auto bound = bounds[index];
        const auto value = params[index];
        if (!nostd::isfinite(bound.min) || !nostd::isfinite(bound.max) ||
            bound.min > bound.max || !nostd::isfinite(value) ||
            value < bound.min || value > bound.max) {
            return {.error =
                        fail(Error::INVALID,
                             "Invalid bound or initial value at %!", index)};
        }
        free_count += bound.min < bound.max;
    }

    const auto initial = score(params, 0);
    if (!is_success(initial)) return {.error = initial.error};
    if (initial.value.feasible && !nostd::isfinite(initial.value.value)) {
        return {.error =
                    fail(Error::INVALID, "Objective score must be finite!")};
    }
    const auto rejected = -nostd::F64_MAX;
    auto best_score = initial.value.feasible ? initial.value.value : rejected;
    if (free_count == 0 || options.evaluations == 1) {
        if (!initial.value.feasible) {
            return {.error =
                        fail(Error::INVALID, "No feasible candidate found!")};
        }
        return {.value = initial.value.value};
    }

    const auto de_budget  = hybrid
                                ? options.evaluations - options.evaluations / 4
                                : options.evaluations;
    const auto population = options.method == Search_Method::RANDOM
                                ? usize{1}
                                : nostd::min(de_budget, options.population);
    usize stride          = 0;
    usize values          = 0;
    usize total           = 0;
    if (!nostd::try_add(&stride, free_count, adaptive ? usize{3} : usize{1}) ||
        !nostd::try_multiply(&values, population, stride) ||
        !nostd::try_multiply(&total, values, usize{2})) {
        return {.error = fail(Error::OUT_OF_MEMORY,
                              "Search population is too large!")};
    }

    const auto allocator   = MIMALLOC_ALLOCATOR;
    const auto batch_width = detail::get_search_batch_width(
        nostd::min(options.concurrency, workspace_count), options.evaluations);
    usize batch_values     = 0;
    usize parameter_values = 0;
    auto* storage          = nostd::allocate_array<f64>(allocator, total);
    auto* vectors =
        nostd::try_multiply(&batch_values, params.size, batch_width) &&
                nostd::try_multiply(&parameter_values, params.size,
                                    adaptive ? usize{2} : usize{1}) &&
                nostd::try_add(&parameter_values, batch_values,
                               parameter_values)
            ? nostd::allocate_array<f32>(allocator, parameter_values)
            : nullptr;
    Result<Candidate_Score> single;
    auto* results = batch_width == 1
                        ? &single
                        : nostd::allocate_array<Result<Candidate_Score>>(
                              allocator, batch_width);
    if (storage == nullptr || vectors == nullptr || results == nullptr) {
        if (batch_width > 1 && results != nullptr)
            nostd::free(allocator, results);
        if (vectors != nullptr) nostd::free(allocator, vectors);
        if (storage != nullptr) nostd::free(allocator, storage);
        return {.error = fail(Error::OUT_OF_MEMORY,
                              "Could not allocate search buffers!")};
    }

    detail::Search_Pool pool;
    defer {
        detail::destroy(&pool);
    };
    detail::use_search_pool(&options, &pool, batch_width);
    defer {
        if (batch_width > 1) nostd::free(allocator, results);
        nostd::free(allocator, vectors);
        nostd::free(allocator, storage);
    };
    auto* parent   = storage;
    auto* next     = storage + values;
    auto* best     = vectors + batch_values;
    auto* snapshot = best + params.size;
    for (usize index = 0; index < bounds.size; ++index) {
        best[index] = params[index];
    }
    parent[free_count] = best_score;
    usize free_index   = 0;
    for (usize index = 0; index < bounds.size; ++index) {
        const auto bound = bounds[index];
        if (bound.min == bound.max) continue;
        const auto lower     = static_cast<f64>(bound.min);
        const auto width     = static_cast<f64>(bound.max) - lower;
        parent[free_index++] = (params[index] - lower) / width;
    }

    if (adaptive) {
        parent[free_count + 1] = options.mutation;
        parent[free_count + 2] = options.crossover;
    }
    auto rng             = nostd::create_random_state(options.seed);
    usize evaluation     = 1;
    Error error          = Error::NONE;
    const auto vector_at = [&](usize slot) noexcept {
        return nostd::create_slice(vectors + slot * params.size, params.size);
    };
    const auto run_batch = [&](usize count) noexcept {
        return score_batch(score, nostd::create_slice(vectors, batch_values),
                           nostd::create_slice(results, count), params.size,
                           options);
    };
    const auto read_score = [&](usize slot, f64* value) noexcept {
        const auto result = results[slot];
        if (!is_success(result)) {
            return batch_width > 1
                       ? fail(result.error, "Candidate evaluation failed!")
                       : result.error;
        }
        if (result.value.feasible && !nostd::isfinite(result.value.value)) {
            return fail(Error::INVALID, "Objective score must be finite!");
        }
        *value = result.value.feasible ? result.value.value : rejected;
        return Error::NONE;
    };
    const auto keep = [&](nostd::Slice<const f32> physical,
                          f64 value) noexcept {
        best_score = value;
        for (usize index = 0; index < params.size; ++index) {
            best[index] = physical[index];
        }
    };
    while (evaluation < options.evaluations && error == Error::NONE) {
        if (evaluation >= de_budget && best_score != rejected) break;
        const auto first        = evaluation % population;
        const bool random       = options.method == Search_Method::RANDOM;
        const bool initializing = random || evaluation < population;
        auto count = nostd::min(batch_width, options.evaluations - evaluation);
        count      = evaluation < de_budget
                         ? nostd::min(count, de_budget - evaluation)
                         : 1;
        if (!random) count = nostd::min(count, population - first);
        for (usize slot = 0; slot < count; ++slot) {
            const auto member = first + slot;
            auto* trial =
                (initializing ? parent : next) + (random ? 0 : member * stride);
            if (initializing || population < 4) {
                if (adaptive) {
                    trial[free_count + 1] = options.mutation;
                    trial[free_count + 2] = options.crossover;
                }
                for (usize index = 0; index < free_count; ++index) {
                    trial[index] = nostd::get_random_f64(&rng);
                }
            } else {
                f64 mutation  = options.mutation;
                f64 crossover = options.crossover;
                if (adaptive) {
                    const auto* previous = parent + member * stride;
                    mutation  = nostd::get_random_f64(&rng) < 0.1
                                    ? 0.1 + 0.9 * nostd::get_random_f64(&rng)
                                    : previous[free_count + 1];
                    crossover = nostd::get_random_f64(&rng) < 0.1
                                    ? nostd::get_random_f64(&rng)
                                    : previous[free_count + 2];
                    trial[free_count + 1] = mutation;
                    trial[free_count + 2] = crossover;
                }
                usize donors[3] = {};
                for (usize donor = 0; donor < 3; ++donor) {
                    auto selected =
                        nostd::get_random_range(&rng, usize{0}, population - 1);
                    while (selected == member ||
                           (donor > 0 && selected == donors[0]) ||
                           (donor > 1 && selected == donors[1])) {
                        selected = nostd::get_random_range(&rng, usize{0},
                                                           population - 1);
                    }
                    donors[donor] = selected;
                }
                const auto forced =
                    nostd::get_random_range(&rng, usize{0}, free_count - 1);
                for (usize index = 0; index < free_count; ++index) {
                    trial[index] = parent[member * stride + index];
                    if (index == forced ||
                        nostd::get_random_f64(&rng) < crossover) {
                        const auto value =
                            parent[donors[0] * stride + index] +
                            mutation * (parent[donors[1] * stride + index] -
                                        parent[donors[2] * stride + index]);
                        trial[index] = nostd::clamp(value, 0.0, 1.0);
                    }
                }
            }
            auto physical = vector_at(slot);
            free_index    = 0;
            for (usize index = 0; index < bounds.size; ++index) {
                const auto bound = bounds[index];
                physical[index]  = bound.min;
                if (bound.min == bound.max) continue;
                const auto lower = static_cast<f64>(bound.min);
                const auto width = static_cast<f64>(bound.max) - lower;
                physical[index] =
                    static_cast<f32>(lower + trial[free_index++] * width);
            }
        }
        error = run_batch(count);
        for (usize slot = 0; slot < count && error == Error::NONE; ++slot) {
            const auto member = first + slot;
            auto* trial =
                (initializing ? parent : next) + (random ? 0 : member * stride);
            f64 value = rejected;
            error     = read_score(slot, &value);
            if (error != Error::NONE) break;
            trial[free_count] = value;
            if (value > best_score) keep(vector_at(slot), value);
            if (!initializing) {
                const auto* previous = parent + member * stride;
                if (value < previous[free_count]) {
                    for (usize index = 0; index < stride; ++index) {
                        trial[index] = previous[index];
                    }
                }
            }
        }
        evaluation += count;
        if (!initializing && first + count == population) {
            auto* old = parent;
            parent    = next;
            next      = old;
        }
    }

    f64 step = 0.125;
    while (error == Error::NONE && evaluation < options.evaluations &&
           step >= 1.0e-6) {
        if (adaptive) {
            for (usize index = 0; index < params.size; ++index) {
                snapshot[index] = best[index];
            }
        }
        const auto* origin = adaptive ? snapshot : best;
        const auto before  = best_score;
        usize pending      = 0;
        const auto flush   = [&]() noexcept {
            if (pending == 0) return;
            error = run_batch(pending);
            for (usize slot = 0; slot < pending && error == Error::NONE;
                 ++slot) {
                f64 value = rejected;
                error     = read_score(slot, &value);
                if (error == Error::NONE && value > best_score) {
                    keep(vector_at(slot), value);
                }
            }
            evaluation += pending;
            pending = 0;
        };
        for (usize axis = 0; axis < bounds.size && error == Error::NONE &&
                             evaluation + pending < options.evaluations;
             ++axis) {
            const auto bound = bounds[axis];
            if (bound.min == bound.max) continue;
            const auto lower = static_cast<f64>(bound.min);
            const auto width = static_cast<f64>(bound.max) - lower;
            const auto base  = (origin[axis] - lower) / width;
            const auto bins  = options.bins.size == 0 ? 0 : options.bins[axis];
            const auto current_bin =
                bins == 0
                    ? 0
                    : nostd::min(bins - 1, static_cast<usize>(
                                               base * static_cast<f64>(bins)));
            for (usize move = 0; move < (bins == 0 ? 2 : bins) &&
                                 evaluation + pending < options.evaluations;
                 ++move) {
                if (bins != 0 && move == current_bin) continue;
                const auto normalized =
                    bins == 0 ? nostd::clamp(base + (move == 0 ? step : -step),
                                             0.0, 1.0)
                              : (static_cast<f64>(move) + 0.5) /
                                    static_cast<f64>(bins);
                const auto value = static_cast<f32>(lower + normalized * width);
                if (value == origin[axis]) continue;
                auto physical = vector_at(pending++);
                for (usize index = 0; index < bounds.size; ++index) {
                    physical[index] = origin[index];
                }
                physical[axis] = value;
                if (!adaptive || pending == batch_width) flush();
                if (error != Error::NONE) break;
            }
        }
        if (error == Error::NONE) flush();
        if (best_score == before) step *= 0.5;
    }

    if (error == Error::NONE && best_score == rejected) {
        error = fail(Error::INVALID, "No feasible candidate found!");
    }
    if (error == Error::NONE) {
        for (usize index = 0; index < params.size; ++index) {
            params[index] = best[index];
        }
    }
    if (error != Error::NONE) return {.error = error};
    return {.value = static_cast<f32>(best_score)};
}

}

auto optimize(nostd::Slice<const Bound> bounds, Objective objective,
              nostd::Slice<Workspace> workspaces,
              nostd::Slice<f32> params) noexcept -> Result<f32> {
    return optimize(bounds, objective, workspaces, params, {});
}

auto optimize(nostd::Slice<const Bound> bounds, Objective objective,
              nostd::Slice<Workspace> workspaces, nostd::Slice<f32> params,
              const Search_Options& options) noexcept -> Result<f32> {
    NOSTD_ASSERT(objective != nullptr);
    NOSTD_ASSERT(!nostd::is_empty(workspaces));
    return search(
        bounds,
        [&](nostd::Slice<const f32> candidate, usize slot) noexcept {
            return Result<Candidate_Score>{
                .value = {.value    = objective(candidate, &workspaces[slot]),
                          .feasible = true}};
        },
        params, workspaces.size, options);
}

auto optimize(nostd::Slice<const Bound> bounds, Checked_Objective objective,
              nostd::Slice<Workspace> workspaces, nostd::Slice<f32> params,
              const Search_Options& options) noexcept -> Result<f32> {
    NOSTD_ASSERT(objective != nullptr);
    NOSTD_ASSERT(!nostd::is_empty(workspaces));
    return search(
        bounds,
        [objective, workspaces](nostd::Slice<const f32> candidate,
                                usize slot) noexcept {
            return objective(candidate, &workspaces[slot]);
        },
        params, workspaces.size, options);
}

}
