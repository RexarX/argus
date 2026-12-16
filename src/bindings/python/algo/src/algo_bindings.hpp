#pragma once

#include <argus/coverage.hpp>
#include <argus/detail/search_pool.hpp>
#include <argus/error.hpp>
#include <argus/optimize.hpp>
#ifdef ARGUS_ENABLE_SIM
#include <argus/placement.hpp>
#endif
#include <nostd/slice.hpp>
#include <nostd/types.hpp>

#include <pybind11/numpy.h>
#include <pybind11/pybind11.h>
#include <pybind11/pytypes.h>

namespace argus::python::algo {

struct Coverage {
    Grid grid;
    pybind11::array targets;
    pybind11::array area;
    pybind11::array groups;
    pybind11::array group_weights;
    pybind11::object accept  = pybind11::none();
    pybind11::object combine = pybind11::none();
};

enum class Metric : u8 { COVERAGE, BLIND_AREA, HIT_DENSITY_CV, CUSTOM_METRIC };

struct Metric_Term {
    Metric kind = Metric::COVERAGE;
    Coverage coverage;
    pybind11::object callback = pybind11::none();
    float weight              = 1.0f;
};

auto make_terms(pybind11::list* owners, const pybind11::tuple& settings,
                usize lidar_count, usize* scratch_words) -> nostd::Slice<Term>;
Error dispatch(void* opaque, usize count, Search_Job job,
               void* context) noexcept;
Error dispatch_native(void* pool, usize count, Search_Job job,
                      void* context) noexcept;
Search_Options options_for(Search_Options options,
                           nostd::Slice<const usize> bins,
                           pybind11::object* dispatcher,
                           argus::detail::Search_Pool* pool);

void bind_optimize(pybind11::module_& m);
void bind_target(pybind11::module_& m);
void bind_coverage(pybind11::module_& m);

#ifdef ARGUS_ENABLE_SIM

auto constraint(const Placement_Poses& poses, void* user) noexcept
    -> Result<bool>;

void bind_placement(pybind11::module_& m);

#endif

#ifdef ARGUS_ENABLE_SCENE_PLACEMENT

void bind_prepared_scene(pybind11::module_& m);

#endif

}
