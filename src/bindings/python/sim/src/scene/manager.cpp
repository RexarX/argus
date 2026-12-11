#include <python_binding.hpp>
#include "../sim_bindings.hpp"

#include <argus/sim/instance.hpp>
#include <argus/sim/scene/manager.hpp>
#include <argus/sim/scene/scene.hpp>
#include <argus/sim/slot_map.hpp>
#include <argus/types.hpp>

#include <pybind11/cast.h>
#include <pybind11/pybind11.h>
#include <pybind11/pytypes.h>

#include <nostd/array.hpp>
#include <nostd/defer.hpp>
#include <nostd/types.hpp>

#include <new>

namespace argus::python::sim {

namespace native = ::argus::sim;

namespace {

py::tuple id_key(native::Scene_Handle id) {
    return py::make_tuple(id.index, id.generation);
}

void copy_geometry(Geometry_Scene* geometry, const py::iterable& meshes) {
    const auto values = read_sequence(meshes);
    if (!nostd::try_reserve(&geometry->meshes, values.size()))
        throw std::bad_alloc{};
    nostd::resize(&geometry->meshes, values.size());
    for (usize i = 0; i < values.size(); ++i) {
        const auto input = view(read_item<Mesh>(values[i]));
        validate_mesh(input);
        auto& mesh = geometry->meshes[i];
        mesh       = create_mesh_with();
        if (!nostd::try_reserve(&mesh.vertices, input.vertices.size) ||
            !nostd::try_reserve(&mesh.triangles, input.triangles.size)) {
            throw std::bad_alloc{};
        }
        nostd::append(&mesh.vertices, input.vertices);
        nostd::append(&mesh.triangles, input.triangles);
    }
}

}

void retain_instance(const py::capsule& manager, native::Scene_Handle scene,
                     const py::capsule& instance) {
    auto parents =
        owner<native::Scene_Manager>(manager, MANAGER)->parent.cast<py::dict>();
    parents[id_key(scene)] = instance;
}

void bind_scene_manager(py::module_& m) {
    using namespace py::literals;
    m.def("create_scene_manager", [] {
        py::dict instances;
        return own(native::create_scene_manager_with(), MANAGER,
                   static_cast<void (*)(native::Scene_Manager*) noexcept>(
                       native::destroy),
                   instances);
    });
    m.def(
        "load_scene",
        [](const py::capsule& handle, const py::iterable& meshes) {
            auto* manager = get<native::Scene_Manager>(handle, MANAGER);
            auto geometry = create_geometry_scene_with();
            defer {
                destroy(&geometry);
            };
            copy_geometry(&geometry, meshes);
            return to_id(checked(native::load_scene(manager, geometry)));
        },
        "manager"_a, "meshes"_a);
    m.def(
        "reload_scene",
        [](const py::capsule& handle, Id scene, const py::iterable& meshes) {
            const auto id = from_id<native::Scene_Handle>(scene);
            auto* manager = get<native::Scene_Manager>(handle, MANAGER);
            require(native::get(manager->scenes, id) != nullptr,
                    "Scene is not loaded");
            auto geometry = create_geometry_scene_with();
            defer {
                destroy(&geometry);
            };
            copy_geometry(&geometry, meshes);
            check(native::reload_scene(manager, id, geometry).error);
        },
        "manager"_a, "scene"_a, "meshes"_a);
    m.def(
        "unload_scene",
        [](const py::capsule& handle, Id scene) {
            const auto id = from_id<native::Scene_Handle>(scene);
            auto* manager = owner<native::Scene_Manager>(handle, MANAGER);
            if (!native::try_unload_scene(&manager->value, id)) return false;
            manager->parent.attr("pop")(id_key(id), py::none());
            return true;
        },
        "manager"_a, "scene"_a);
    m.def(
        "rebuild_trace",
        [](const py::capsule& handle, const py::capsule& instance, Id scene) {
            const auto id = from_id<native::Scene_Handle>(scene);
            auto* manager = get<native::Scene_Manager>(handle, MANAGER);
            require(native::get(manager->scenes, id) != nullptr,
                    "Scene is not loaded");
            check(native::rebuild_trace(
                      manager, *get<native::Instance>(instance, INSTANCE), id)
                      .error);
            retain_instance(handle, id, instance);
        },
        "manager"_a, "instance"_a, "scene"_a);
    m.def(
        "has_mesh",
        [](const py::capsule& handle, Id scene, Id mesh) {
            return native::has_mesh(
                *get<native::Scene_Manager>(handle, MANAGER),
                from_id<native::Scene_Handle>(scene),
                from_id<native::Mesh_Handle>(mesh));
        },
        "manager"_a, "scene"_a, "mesh"_a);
    m.def(
        "get_mesh_count",
        [](const py::capsule& handle, Id scene) {
            return native::get_mesh_count(
                *get<native::Scene_Manager>(handle, MANAGER),
                from_id<native::Scene_Handle>(scene));
        },
        "manager"_a, "scene"_a);
    m.def(
        "get_mesh_id",
        [](const py::capsule& handle, Id scene, u32 index) {
            const auto id       = from_id<native::Scene_Handle>(scene);
            const auto& manager = *get<native::Scene_Manager>(handle, MANAGER);
            if (index >= native::get_mesh_count(manager, id)) return Id{};
            return to_id(native::get_mesh_handle(manager, id, index));
        },
        "manager"_a, "scene"_a, "index"_a);
    m.def(
        "get_scene_revision",
        [](const py::capsule& handle, Id scene) {
            return native::get_scene_revision(
                *get<native::Scene_Manager>(handle, MANAGER),
                from_id<native::Scene_Handle>(scene));
        },
        "manager"_a, "scene"_a);
    m.def(
        "is_scene_dirty",
        [](const py::capsule& handle, Id scene) {
            return native::is_scene_dirty(
                *get<native::Scene_Manager>(handle, MANAGER),
                from_id<native::Scene_Handle>(scene));
        },
        "manager"_a, "scene"_a);
    m.def(
        "get_accel",
        [](const py::capsule& handle, Id scene) {
            const auto* manager = get<native::Scene_Manager>(handle, MANAGER);
            const auto id       = from_id<native::Scene_Handle>(scene);
            require(native::is_valid(native::get_accel(*manager, id)),
                    "No committed acceleration structure");
            return own(Scene_Handle{.manager = manager, .id = id}, SCENE,
                       destroy_scene, handle);
        },
        "manager"_a, "scene"_a);
}

}
