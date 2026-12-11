#include <numpy_binding.hpp>
#include <python_binding.hpp>
#include "../sim_bindings.hpp"

#include <argus/sim/scene/manager.hpp>
#include <argus/sim/systems/scan.hpp>
#include <argus/sim/world.hpp>
#include <argus/types.hpp>

#include <nostd/slice.hpp>
#include <nostd/types.hpp>

#include <pybind11/cast.h>
#include <pybind11/pybind11.h>
#include <pybind11/pytypes.h>

namespace argus::python::sim {

namespace {

constexpr const char* SCAN = "argus.sim.Scan_State";

}

void bind_scan_state(py::module_& m) {
    using namespace py::literals;

    m.def("create_scan_state", [] {
        return own(::argus::sim::create_scan_state_with(), SCAN,
                   static_cast<void (*)(::argus::sim::Scan_State*) noexcept>(
                       ::argus::sim::destroy));
    });
    m.def(
        "update_scan",
        [](const py::capsule& world, const py::capsule& state,
           const py::capsule& manager, Id active, u8 max_bounces) {
            const auto& simulation = *get<::argus::sim::World>(world, WORLD);
            auto* scan             = get<::argus::sim::Scan_State>(state, SCAN);
            require(::argus::sim::get_entity_count_of_type(
                        simulation, ::argus::sim::Entity_Type::MIRROR) <=
                        nostd::U16_MAX,
                    "Too many mirrors");
            scan->max_bounces = max_bounces;
            check(::argus::sim::update_scan(
                      simulation, scan,
                      *get<::argus::sim::Scene_Manager>(manager, MANAGER),
                      from_id<::argus::sim::Scene_Handle>(active))
                      .error);
        },
        "world"_a, "state"_a, "manager"_a, "active"_a = Id{},
        "max_bounces"_a = 0);
    m.def(
        "get_scan_hits",
        [](const py::capsule& handle) {
            const auto* scan = get<::argus::sim::Scan_State>(handle, SCAN);
            return to_numpy(
                nostd::Slice<const Hit>{scan->hits.data, scan->hits.size});
        },
        "state"_a);
}

}
