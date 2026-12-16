#include <argus/optimize.h>

#include <algo_binding.hpp>
#include <binding.hpp>

#include <argus/bound.h>
#include <argus/types.h>
#include <argus/allocator.hpp>
#include <argus/bound.hpp>
#include <argus/detail/search_pool.hpp>
#include <argus/error.hpp>
#include <argus/optimize.hpp>
#include <argus/workspace.hpp>

#include <nostd/math.hpp>
#include <nostd/mem/arena.hpp>
#include <nostd/slice.hpp>
#include <nostd/string_view.hpp>
#include <nostd/types.hpp>

#include <cstddef>

namespace argus::binding {

Error callback_error(Argus_Status value, const char* message) noexcept {
    if (value == ARGUS_OK) return Error::NONE;
    const auto error =
        value <= ARGUS_INVALID ? static_cast<Error>(value) : Error::INVALID;
    return fail(error, nostd::String_View{message});
}

Error dispatch_search(void* user, usize count, Search_Job job,
                      void* context) noexcept {
    const auto& options = *static_cast<const Argus_Search_Options*>(user);
    return callback_error(
        options.dispatch(options.dispatch_user, count, job, context),
        "Search dispatcher failed!");
}

Argus_Status search_options(const Argus_Search_Options* input,
                            Search_Options* out) noexcept {
    if (input == nullptr) return ARGUS_OK;
    if (input->method > ARGUS_ADAPTIVE_HYBRID ||
        !valid_span(input->bins, input->bin_count) || input->concurrency == 0) {
        return invalid("Invalid search options!");
    }
    *out = {input->seed,
            input->evaluations,
            input->population,
            input->mutation,
            input->crossover,
            static_cast<Search_Method>(input->method),
            {input->bins, input->bin_count},
            input->dispatch == nullptr ? nullptr : dispatch_search,
            const_cast<Argus_Search_Options*>(input),
            input->concurrency,
            input->worker_count};
    return ARGUS_OK;
}

}

using namespace argus;
using namespace argus::binding;

namespace {

struct Objective_Context {
    Argus_Objective fn = nullptr;
    void* user         = nullptr;
};

Result<Candidate_Score> objective(nostd::Slice<const f32> params,
                                  Workspace* workspace) noexcept {
    const auto& context = *static_cast<Objective_Context*>(workspace->user);
    Argus_Candidate_Score out{};
    const auto result =
        context.fn(context.user, params.data, params.size, &out);
    return {.value = {out.value, out.feasible},
            .error = callback_error(result, "Objective callback failed")};
}

}

Argus_Search_Options argus_search_options(void) noexcept {
    const Search_Options native;
    return {native.seed,       native.evaluations,
            native.population, native.mutation,
            native.crossover,  static_cast<Argus_Search_Method>(native.method),
            nullptr,           0,
            nullptr,           nullptr,
            native.concurrency, native.worker_count};
}

Argus_Status argus_optimize(const Argus_Bound* bounds, size_t count,
                                 Argus_Objective callback, void* user,
                                 float* params,
                                 const Argus_Search_Options* options,
                                 float* score) noexcept {
    if (callback == nullptr || score == nullptr || !valid_span(params, count)) {
        return invalid("Missing objective, parameters, or score output!");
    }
    Search_Options search{};
    auto result = search_options(options, &search);
    if (result != ARGUS_OK) return result;
    nostd::Arena arena;
    nostd::init(&arena, {.backing = MIMALLOC_ALLOCATOR});
    nostd::Slice<Bound> native;
    nostd::Slice<Workspace> workspaces;
    result = convert(&arena, bounds, count, &native);
    const auto lanes = argus::detail::get_search_batch_width(
        search.concurrency, search.evaluations);
    if (result == ARGUS_OK && !make_slice(&arena, lanes, &workspaces)) {
        result = out_of_memory();
    }
    if (result == ARGUS_OK) {
        Objective_Context context{callback, user};
        for (auto& workspace : workspaces) {
            workspace.user = &context;
        }
        const auto solution =
            optimize(native, objective, workspaces, {params, count}, search);
        result = status(solution.error);
        if (is_success(solution)) *score = solution.value;
    }
    nostd::destroy(&arena);
    return result;
}
