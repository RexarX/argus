#include <numpy_binding.hpp>
#include <python_binding.hpp>
#include "../sim_bindings.hpp"

#include <argus/error.hpp>
#include <argus/sim/backend.hpp>
#include <argus/sim/instance.hpp>
#include <argus/sim/scene/scene.hpp>
#include <argus/types.hpp>
#include <nostd/types.hpp>
#include <validation.hpp>

#include <nostd/slice.hpp>

#include <pybind11/cast.h>
#include <pybind11/conduit/wrap_include_python_h.h>
#include <pybind11/gil.h>
#include <pybind11/pybind11.h>
#include <pybind11/pytypes.h>

#include <utility>

namespace argus::python::sim {

namespace {

Result<void> trace_callback(void* user, nostd::Slice<const Ray> rays,
                            nostd::Slice<Hit> hits) noexcept {
    py::gil_scoped_acquire acquire;
    try {
        const py::handle callback(static_cast<PyObject*>(user));
        const auto output = from_numpy<Hit>(callback(to_numpy(rays)));
        if (!output) {
            throw py::cast_error("Trace callback must return a Hit array");
        }
        if (static_cast<usize>(output.shape(0)) != hits.size)
            throw py::value_error("Trace callback must return one hit per ray");
        copy_numpy(output.dtype(), hits.data, output.data(), hits.size,
                   sizeof(Hit));
        clear_misses(hits);
        return {};
    } catch (...) {
        save_callback_error();
        return {.error = Error::INVALID};
    }
}

}

void bind_scene(py::module_& m) {
    using namespace py::literals;

    m.def(
        "create_scene",
        [](const py::capsule& handle, Mesh mesh) {
            const auto instance =
                *get<::argus::sim::Instance>(handle, INSTANCE);
            const auto input = view(mesh);
            validate_mesh(input);
            const auto result = run(
                [&] { return ::argus::sim::create_scene(instance, input); });
            return own(Scene_Handle{.value = result.value}, SCENE,
                       destroy_scene, handle);
        },
        "instance"_a, "mesh"_a,
        "Build an acceleration structure from an indexed mesh.");
    m.def(
        "create_callback_scene",
        [](const py::capsule& handle, py::function callback) {
            const auto scene = checked(::argus::sim::create_scene(
                *get<::argus::sim::Instance>(handle, INSTANCE),
                ::argus::sim::User_Trace{trace_callback, callback.ptr()}));
            return own(Scene_Handle{.value = scene}, SCENE, destroy_scene,
                       handle, std::move(callback));
        },
        "instance"_a, "trace"_a,
        "Use a Python callback that returns one Hit per input Ray.");
    m.def(
        "scene_backend",
        [](const py::capsule& scene) {
            return static_cast<u8>(::argus::sim::backend_of(get_scene(scene)));
        },
        "scene"_a);
    m.def(
        "trace",
        [](const py::capsule& handle, nostd::Slice<const Ray> rays) {
            const auto scene = get_scene(handle);
            for (const auto& ray : rays) {
                require(binding::valid_ray(ray),
                        "Invalid ray origin, direction, or range");
            }
            py::list scratch;
            const auto output = make_buffer<Hit>(&scratch, rays.size);
            run([&] { return ::argus::sim::trace(scene, rays, output); });
            return to_numpy(output);
        },
        "scene"_a, "rays"_a,
        "Trace rays and return a hit record for each input ray.");
}

}
