#include <numpy_binding.hpp>
#include <python_binding.hpp>
#include "algo_bindings.hpp"

#include <argus/bound.hpp>
#include <argus/lidar.hpp>
#include <argus/mirror.hpp>
#include <argus/target.hpp>

#include <nostd/math.hpp>
#include <nostd/slice.hpp>
#include <nostd/types.hpp>

#include <pybind11/cast.h>
#include <pybind11/pybind11.h>
#include <pybind11/pytypes.h>

namespace argus::python::algo {

void bind_target(py::module_& m) {
    using namespace py::literals;

    m.attr("LIDAR")  = static_cast<int>(Subject::LIDAR);
    m.attr("MIRROR") = static_cast<int>(Subject::MIRROR);
    m.attr("X")      = static_cast<int>(Variable::X);
    m.attr("Y")      = static_cast<int>(Variable::Y);
    m.attr("Z")      = static_cast<int>(Variable::Z);
    m.attr("YAW")    = static_cast<int>(Variable::YAW);
    m.attr("PITCH")  = static_cast<int>(Variable::PITCH);
    m.attr("ROLL")   = static_cast<int>(Variable::ROLL);
    m.attr("SCALE")  = static_cast<int>(Variable::SCALE);
    m.attr("RANGE")  = static_cast<int>(Variable::RANGE);
    m.attr("WIDTH")  = static_cast<int>(Variable::WIDTH);
    m.attr("HEIGHT") = static_cast<int>(Variable::HEIGHT);

    py::class_<Target>(m, "Target")
        .def(py::init([](f32 min, f32 max, u32 index, u8 subject, u8 variable,
                         bool bounded) {
                 return Target{min,
                               max,
                               index,
                               static_cast<Subject>(subject),
                               static_cast<Variable>(variable),
                               bounded};
             }),
             "min"_a = 0.0f, "max"_a = 0.0f, "index"_a = 0u,
             "subject"_a  = static_cast<u8>(Subject::LIDAR),
             "variable"_a = static_cast<u8>(Variable::X), "bounded"_a = false)
        .def_readwrite("min", &Target::min)
        .def_readwrite("max", &Target::max)
        .def_readwrite("index", &Target::index)
        .def_property(
            "subject",
            [](const Target& value) { return static_cast<u8>(value.subject); },
            [](Target& value, u8 field) {
                value.subject = static_cast<Subject>(field);
            })
        .def_property(
            "variable",
            [](const Target& value) { return static_cast<u8>(value.variable); },
            [](Target& value, u8 field) {
                value.variable = static_cast<Variable>(field);
            })
        .def_readwrite("bounded", &Target::bounded);

    m.def(
        "validate_targets",
        [](nostd::Slice<const Target> targets, usize lidars, usize mirrors) {
            py::list scratch;
            check(argus::validate(targets,
                                  make_buffer<argus::Lidar>(&scratch, lidars),
                                  make_buffer<Mirror>(&scratch, mirrors))
                      .error);
        },
        "targets"_a, "lidar_count"_a, "mirror_count"_a);
    m.def(
        "copy_bounds",
        [](nostd::Slice<const Target> targets) {
            py::list scratch;
            const auto result = make_buffer<Bound>(&scratch, targets.size);
            for (const auto& target : targets) {
                require(target.bounded && nostd::isfinite(target.min) &&
                            nostd::isfinite(target.max) &&
                            target.min <= target.max,
                        "Expected finite, ordered target bounds!");
            }
            argus::copy_bounds(targets, result);
            return to_numpy(result);
        },
        "targets"_a);
    m.def(
        "read_targets",
        [](nostd::Slice<const Target> targets, const py::iterable& lidars,
           nostd::Slice<const Mirror> mirrors) {
            py::list scratch;
            const auto input =
                make_views<argus::Lidar, Lidar>(&scratch, lidars);
            const auto result = make_buffer<float>(&scratch, targets.size);
            (void)count_rays(input);
            check(argus::validate(targets, input, mirrors).error);
            argus::read(targets, input, mirrors, result);
            return to_numpy(result);
        },
        "targets"_a, "lidars"_a, "mirrors"_a);
    m.def(
        "apply_targets",
        [](nostd::Slice<const Target> targets, const py::iterable& lidars,
           nostd::Slice<Mirror> mirrors, nostd::Slice<const float> params) {
            if (params.size != targets.size)
                throw py::value_error("Parameter and target counts differ!");
            py::list scratch;
            const auto input =
                make_views<argus::Lidar, Lidar>(&scratch, lidars);
            (void)count_rays(input);
            check(argus::validate(targets, input, mirrors).error);
            argus::apply(targets, input, mirrors, params);
            return py::make_tuple(copy_lidars(input), mirrors);
        },
        "targets"_a, "lidars"_a, "mirrors"_a, "params"_a);
}

}
