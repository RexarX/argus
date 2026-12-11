#include <bind.hpp>
#include <numpy_binding.hpp>
#include "algo_bindings.hpp"

#include <argus/bound.hpp>
#include <argus/target.hpp>
#ifdef ARGUS_ENABLE_SIM
#include <argus/placement.hpp>
#endif

#include <pybind11/pybind11.h>

namespace argus::python {

void bind_algo(pybind11::module_* module) {
    auto& m = *module;
    algo::bind_optimize(m);
    algo::bind_target(m);
    algo::bind_coverage(m);
    m.attr("Bound").attr("dtype")  = scalar_dtype<Bound>();
    m.attr("Target").attr("dtype") = scalar_dtype<Target>();
#ifdef ARGUS_ENABLE_SIM
    algo::bind_placement(m);
    m.attr("PlacementLimit").attr("dtype")  = scalar_dtype<Placement_Limit>();
    m.attr("PlacementAnchor").attr("dtype") = scalar_dtype<Placement_Anchor>();
#endif
#ifdef ARGUS_ENABLE_SCENE_PLACEMENT
    algo::bind_prepared_scene(m);
#endif
}

}
