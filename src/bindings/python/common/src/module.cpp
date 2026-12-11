#include <bind.hpp>
#include <numpy_binding.hpp>
#include <python_binding.hpp>
#include "scene_config_binding.hpp"

#include <argus/allocator.hpp>
#include <argus/error.hpp>
#include <argus/import.hpp>
#include <argus/lidar.hpp>
#include <argus/lidar_config.hpp>
#include <argus/mirror_config.hpp>
#include <argus/scene_config.hpp>
#include <argus/types.hpp>

#include <nostd/array.hpp>
#include <nostd/defer.hpp>
#include <nostd/mem/allocator.hpp>
#include <nostd/slice.hpp>
#include <nostd/string_view.hpp>
#include <nostd/types.hpp>

#include <pybind11/cast.h>
#include <pybind11/conduit/wrap_include_python_h.h>
#include <pybind11/numpy.h>
#include <pybind11/pybind11.h>
#include <pybind11/pytypes.h>

namespace argus::python {

namespace {

constexpr char LIDAR_CONFIG[]  = "argus.Lidar_Config";
constexpr char MIRROR_CONFIG[] = "argus.Mirror_Config";

const char* utf8_string(const py::str& value) {
    Py_ssize_t size  = 0;
    const auto* data = PyUnicode_AsUTF8AndSize(value.ptr(), &size);
    if (data == nullptr) throw py::error_already_set{};
    require(nostd::String_View{data}.size == static_cast<usize>(size),
            "Paths and device IDs must not contain NUL bytes!");
    return data;
}

template <typename Config, auto Load, auto Save>
void bind_config(py::module_& module, const char* type, const char* load_name,
                 const char* save_name) {
    using namespace py::literals;
    module.def(
        load_name,
        [type](const py::str& path) {
            const nostd::String_View filename{utf8_string(path)};
            const auto result =
                run([&] { return Load(filename, MIMALLOC_ALLOCATOR); });
            return own(result.value, type,
                       static_cast<void (*)(Config*) noexcept>(argus::destroy));
        },
        "path"_a);
    module.def(
        save_name,
        [type](const py::capsule& config, const py::str& path) {
            check(Save(*get<Config>(config, type),
                       nostd::String_View{utf8_string(path)})
                      .error);
        },
        "config"_a, "path"_a);
}

py::array copy_pattern(Pattern pattern) {
    defer {
        destroy(&pattern);
    };
    return to_numpy(nostd::Slice<const Float3>{pattern.directions.data,
                                               pattern.directions.size});
}

Mesh copy_mesh(const argus::Mesh& mesh) {
    const auto view = create_view(mesh);
    return {to_numpy(view.vertices), to_numpy(view.triangles)};
}

}

void bind_common(py::module_* module) {
    using namespace py::literals;
    auto& m = *module;
    bind_config<Scene_Config, load_scene_config, save_scene_config>(
        m, common::SCENE_CONFIG, "load_scene_config", "save_scene_config");
    bind_config<Lidar_Config, load_lidar_config, save_lidar_config>(
        m, LIDAR_CONFIG, "load_lidar_config", "save_lidar_config");
    bind_config<Mirror_Config, load_mirror_config, save_mirror_config>(
        m, MIRROR_CONFIG, "load_mirror_config", "save_mirror_config");
    m.def(
        "validate_scene_config",
        [](const py::capsule& config) {
            check(validate_scene_config(
                      *get<Scene_Config>(config, common::SCENE_CONFIG))
                      .error);
        },
        "config"_a);
    m.def(
        "import_device_preset",
        [](const py::capsule& config, const py::str& path, const py::str& id) {
            check(import_device_preset(
                      get<Scene_Config>(config, common::SCENE_CONFIG),
                      nostd::String_View{utf8_string(path)},
                      nostd::String_View{utf8_string(id)})
                      .error);
        },
        "config"_a, "path"_a, "id"_a);
    m.def(
        "load_ray_pattern",
        [](const py::str& path) {
            const nostd::String_View filename{utf8_string(path)};
            return copy_pattern(run([&] {
                                    return load_ray_pattern(filename,
                                                            MIMALLOC_ALLOCATOR);
                                }).value);
        },
        "path"_a);
    m.def(
        "create_ray_pattern",
        [](const py::capsule& config) {
            const auto& preset = *get<Lidar_Config>(config, LIDAR_CONFIG);
            return copy_pattern(checked(
                create_ray_pattern(preset.pattern, MIMALLOC_ALLOCATOR)));
        },
        "config"_a);
    m.def(
        "import_mesh",
        [](const py::str& path) {
            const auto* filename = utf8_string(path);
            auto mesh            = run([&] {
                            return import_mesh(filename, MIMALLOC_ALLOCATOR);
                                   }).value;
            defer {
                destroy(&mesh);
            };
            return copy_mesh(mesh);
        },
        "path"_a);
    m.def(
        "import_scene",
        [](const py::str& path) {
            const auto* filename = utf8_string(path);
            auto scene           = run([&] {
                             return import_scene(filename, MIMALLOC_ALLOCATOR);
                                   }).value;
            defer {
                destroy(&scene);
            };
            py::list meshes(scene.meshes.size);
            for (usize index = 0; index < scene.meshes.size; ++index) {
                meshes[index] = py::cast(copy_mesh(scene.meshes[index]));
            }
            return meshes;
        },
        "path"_a);
}

}
