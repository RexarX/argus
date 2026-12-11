#include <python_binding.hpp>
#include "../sim_bindings.hpp"

#include <argus/sim/instance.hpp>
#include <argus/sim/scene/manager.hpp>
#include <argus/sim/systems/trace.hpp>

#include <pybind11/cast.h>
#include <pybind11/pybind11.h>
#include <pybind11/pytypes.h>

namespace argus::python::sim {

void bind_update_trace(py::module_& m) {
    using namespace py::literals;

    m.def(
        "update_trace",
        [](const py::capsule& handle, const py::capsule& instance, Id active) {
            auto* manager = get<::argus::sim::Scene_Manager>(handle, MANAGER);
            const auto id = from_id<::argus::sim::Scene_Handle>(active);
            const bool rebuilding = ::argus::sim::is_scene_dirty(*manager, id);
            check(::argus::sim::update_trace(
                      manager, *get<::argus::sim::Instance>(instance, INSTANCE),
                      id)
                      .error);
            if (rebuilding) retain_instance(handle, id, instance);
        },
        "manager"_a, "instance"_a, "active"_a = Id{});
}

}
