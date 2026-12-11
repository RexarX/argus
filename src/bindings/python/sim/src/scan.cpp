#include <numpy_binding.hpp>
#include <python_binding.hpp>
#include "sim_bindings.hpp"

#include <argus/lidar.hpp>
#include <argus/math.hpp>
#include <argus/mirror.hpp>
#include <argus/sim/scan.hpp>
#include <argus/types.hpp>

#include <nostd/slice.hpp>
#include <nostd/types.hpp>

#include <pybind11/cast.h>
#include <pybind11/pybind11.h>
#include <pybind11/pytypes.h>

namespace argus::python::sim {

void bind_scan(py::module_& m) {
    using namespace py::literals;

    m.def(
        "get_ray_count",
        [](const py::iterable& lidars) {
            py::list scratch;
            const auto input =
                make_views<argus::Lidar, Lidar>(&scratch, lidars);
            return count_rays(input, false);
        },
        "lidars"_a);
    m.def(
        "cast",
        [](const py::capsule& handle, const py::iterable& lidars,
           nostd::Slice<const Mirror> mirrors, u8 max_bounces,
           nostd::Slice<const Float3x3> lidar_frames,
           nostd::Slice<const Float3x3> mirror_frames) {
            const auto scene = get_scene(handle);
            py::list scratch;
            const auto input =
                make_views<argus::Lidar, Lidar>(&scratch, lidars);
            if ((lidar_frames.size != 0 && lidar_frames.size != input.size) ||
                (mirror_frames.size != 0 &&
                 mirror_frames.size != mirrors.size)) {
                throw py::value_error(
                    "Rotation counts must match their device counts!");
            }
            require(mirrors.size <= nostd::U16_MAX, "Too many mirrors");
            const auto count  = count_rays(input);
            const auto output = make_buffer<Hit>(&scratch, count);
            run([&] {
                return ::argus::sim::cast(scene, input, mirrors, max_bounces,
                                          output, lidar_frames, mirror_frames);
            });
            return to_numpy(output);
        },
        "scene"_a, "lidars"_a, "mirrors"_a = nostd::Slice<const Mirror>{},
        "max_bounces"_a      = 0,
        "lidar_rotations"_a  = nostd::Slice<const Float3x3>{},
        "mirror_rotations"_a = nostd::Slice<const Float3x3>{},
        "Scan lidars in sequence and return one Hit per pattern direction.");
}

}
