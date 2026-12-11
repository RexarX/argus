#include <python_binding.hpp>
#include "../sim_bindings.hpp"

#include <argus/sim/scene/manager.hpp>
#include <argus/sim/systems/entities.hpp>
#include <argus/sim/world.hpp>

#include <pybind11/cast.h>
#include <pybind11/pybind11.h>
#include <pybind11/pytypes.h>

namespace argus::python::sim {

namespace {

constexpr const char* SYNC = "argus.sim.Mesh_Sync";

struct Mesh_Sync {
    ::argus::sim::World* world;
    ::argus::sim::Mesh_Sync_State state;
};

}

void bind_mesh_entities(py::module_& m) {
    using namespace py::literals;

    m.def(
        "create_mesh_sync",
        [](const py::capsule& world) {
            return own(
                Mesh_Sync{get<::argus::sim::World>(world, WORLD),
                          ::argus::sim::create_mesh_sync_state_with()},
                SYNC,
                +[](Mesh_Sync* value) noexcept {
                    ::argus::sim::destroy(value->world, &value->state);
                },
                world);
        },
        "world"_a);
    m.def(
        "update_mesh_entities",
        [](const py::capsule& state, const py::capsule& manager, Id active) {
            auto* sync = get<Mesh_Sync>(state, SYNC);
            check(::argus::sim::update_mesh_entities(
                      sync->world, &sync->state,
                      *get<::argus::sim::Scene_Manager>(manager, MANAGER),
                      from_id<::argus::sim::Scene_Handle>(active))
                      .error);
        },
        "state"_a, "manager"_a, "active"_a = Id{});
}

}
