#include <bind.hpp>
#include <numpy_binding.hpp>
#include "sim_bindings.hpp"

#include <pybind11/cast.h>
#include <pybind11/pybind11.h>
#include <pybind11/pytypes.h>

namespace argus::python {

void bind_sim(pybind11::module_* module) {
    auto& m = *module;
    m.doc() = "Ray tracing, LiDAR scans, and simulation state.";
    m.def("library_name", [] { return "argus::sim"; });
    auto id = py::class_<Id>(
        m, "Id",
        "Generational identifier. Default construction gives an empty ID.");
    id.def(py::init<>())
        .def_readonly("index", &Id::index)
        .def_readonly("generation", &Id::generation)
        .def("__bool__", [](Id value) { return value.generation != 0u; })
        .def(
            "__eq__",
            [](Id a, Id b) {
                return a.index == b.index && a.generation == b.generation;
            },
            py::is_operator());
    id.attr("dtype") = scalar_dtype<Id>();

    sim::bind_backend(m);
    sim::bind_instance(m);
    sim::bind_scene(m);
    sim::bind_scan(m);
    sim::bind_world(m);
    m.attr("MeshRef").attr("dtype") = scalar_dtype<Mesh_Ref>();
    sim::bind_scene_manager(m);
    sim::bind_mesh_entities(m);
    sim::bind_update_trace(m);
    sim::bind_scan_state(m);
}

}
