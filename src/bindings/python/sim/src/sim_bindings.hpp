#pragma once

#include <argus/sim/scene/manager.hpp>

#include <pybind11/pybind11.h>

namespace argus::python::sim {

inline constexpr const char* WORLD   = "argus.sim.World";
inline constexpr const char* MANAGER = "argus.sim.Scene_Manager";

void retain_instance(const pybind11::capsule& manager,
                     ::argus::sim::Scene_Handle scene,
                     const pybind11::capsule& instance);

void bind_backend(pybind11::module_& m);
void bind_instance(pybind11::module_& m);
void bind_scene(pybind11::module_& m);
void bind_scan(pybind11::module_& m);
void bind_world(pybind11::module_& m);
void bind_scene_manager(pybind11::module_& m);
void bind_mesh_entities(pybind11::module_& m);
void bind_update_trace(pybind11::module_& m);
void bind_scan_state(pybind11::module_& m);

}
