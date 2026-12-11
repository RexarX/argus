#include <bind.hpp>
#include <numpy_binding.hpp>
#include <python_binding.hpp>

#include <argus/lidar.hpp>
#include <argus/math.hpp>
#include <argus/mirror.hpp>
#include <argus/types.hpp>

#include <nostd/math.hpp>
#include <nostd/slice.hpp>
#include <nostd/types.hpp>

#include <pybind11/cast.h>
#include <pybind11/numpy.h>
#include <pybind11/pybind11.h>
#include <pybind11/pytypes.h>

namespace argus::python {

void bind_data(py::module_* module) {
#if defined(ARGUS_ENABLE_COMMON) || defined(ARGUS_ENABLE_SIM) || defined(ARGUS_ENABLE_ALGO)
    using namespace py::literals;
    auto mesh = py::class_<Mesh>(*module, "Mesh");
    mesh.def(
        py::init([](const py::array& vertices, const py::array& triangles) {
            return Mesh{snapshot_numpy<Float3>(vertices),
                        snapshot_numpy<Uint3>(triangles)};
        }),
        "vertices"_a  = nostd::Slice<const Float3>{},
        "triangles"_a = nostd::Slice<const Uint3>{});
    bind_array<Float3>(&mesh, "vertices", &Mesh::vertices);
    bind_array<Uint3>(&mesh, "triangles", &Mesh::triangles);
    auto lidar = py::class_<Lidar>(*module, "Lidar");
    lidar
        .def(py::init([](const py::array& directions, Float3 position,
                         Orientation orientation, float scale, float distance) {
                 return Lidar{snapshot_numpy<Float3>(directions), position,
                              orientation, scale, distance};
             }),
             "directions"_a, "position"_a = Float3{},
             "orientation"_a = Orientation{}, "scale"_a = 1.0f,
             "distance"_a = 0.0f)
        .def_readwrite("position", &Lidar::position)
        .def_readwrite("orientation", &Lidar::orientation)
        .def_readwrite("scale", &Lidar::scale)
        .def_readwrite("distance", &Lidar::distance);
    bind_array<Float3>(&lidar, "directions", &Lidar::directions);
    py::class_<Mirror>(*module, "Mirror")
        .def(py::init([](Float3 position, Orientation orientation, f32 width,
                         f32 height) {
                 return Mirror{position, orientation, {width, height}};
             }),
             "position"_a, "orientation"_a, "width"_a, "height"_a)
        .def_readwrite("position", &Mirror::position)
        .def_readwrite("orientation", &Mirror::orientation)
        .def_property(
            "width", [](const Mirror& value) { return value.extent.width; },
            [](Mirror& value, f32 size) { value.extent.width = size; })
        .def_property(
            "height", [](const Mirror& value) { return value.extent.height; },
            [](Mirror& value, f32 size) { value.extent.height = size; });
    py::class_<Ray>(*module, "Ray")
        .def(py::init<Float3, Float3, float>(), "origin"_a, "direction"_a,
             "max_distance"_a)
        .def_readwrite("origin", &Ray::origin)
        .def_readwrite("direction", &Ray::direction)
        .def_readwrite("max_distance", &Ray::max_distance);
    py::class_<Hit>(*module, "Hit")
        .def(py::init<>())
        .def_readwrite("position", &Hit::position)
        .def_readwrite("normal", &Hit::normal)
        .def_readwrite("distance", &Hit::distance)
        .def_readwrite("facing", &Hit::facing)
        .def_readwrite("primitive", &Hit::primitive)
        .def_readwrite("mirror", &Hit::mirror)
        .def_readwrite("bounces", &Hit::bounces)
        .def_readwrite("hit", &Hit::hit);
    module->attr("Mirror").attr("dtype") = scalar_dtype<Mirror>();
    module->attr("Ray").attr("dtype")    = scalar_dtype<Ray>();
    module->attr("Hit").attr("dtype")    = scalar_dtype<Hit>();
    module->def(
        "uniform_pattern",
        [](float fov, float vertical_fov, u32 columns, u32 rows) {
            if (rows == 0 || columns == 0 ||
                columns > nostd::USIZE_MAX / rows || !nostd::isfinite(fov) ||
                !nostd::isfinite(vertical_fov) ||
                (vertical_fov == 0.0f && rows != 1)) {
                throw py::value_error("Invalid pattern dimensions!");
            }
            py::list scratch;
            const auto result = make_buffer<Float3>(
                &scratch, static_cast<usize>(columns) * rows);
            Pattern pattern{
                .directions = {.data = result.data, .size = result.size}};
            fill_uniform_pattern(fov, vertical_fov, columns, rows, &pattern);
            return to_numpy(result);
        },
        "fov"_a, "vertical_fov"_a, "columns"_a, "rows"_a,
        "Generate unit directions for a uniform angular scan in radians.");
#else
    (void)module;
#endif
}

}
