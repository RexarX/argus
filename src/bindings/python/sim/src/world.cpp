#include <numpy_binding.hpp>
#include <python_binding.hpp>
#include "sim_bindings.hpp"

#include <argus/allocator.hpp>
#include <argus/lidar.hpp>
#include <argus/math.hpp>
#include <argus/mirror.hpp>
#include <argus/sim/entity.hpp>
#include <argus/sim/scene/manager.hpp>
#include <argus/sim/world.hpp>
#include <argus/types.hpp>

#include <nostd/array.hpp>
#include <nostd/slice.hpp>
#include <nostd/types.hpp>

#include <pybind11/cast.h>
#include <pybind11/pybind11.h>
#include <pybind11/pytypes.h>

#include <new>

namespace argus::python::sim {

namespace native = ::argus::sim;
using native::Entity;

void bind_world(py::module_& m) {
    using namespace py::literals;

    m.attr("LIDAR")  = static_cast<u8>(native::Entity_Type::LIDAR);
    m.attr("MIRROR") = static_cast<u8>(native::Entity_Type::MIRROR);
    m.attr("MESH")   = static_cast<u8>(native::Entity_Type::MESH);

    py::class_<::argus::sim::Pose>(m, "Pose")
        .def(py::init<Float3, Orientation>(), "position"_a, "orientation"_a)
        .def_readwrite("position", &::argus::sim::Pose::position)
        .def_readwrite("orientation", &::argus::sim::Pose::orientation);
    py::class_<Mesh_Ref>(m, "MeshRef")
        .def(py::init<Id, Id>(), "scene"_a, "mesh"_a)
        .def_readwrite("scene", &Mesh_Ref::scene)
        .def_readwrite("mesh", &Mesh_Ref::mesh);

    m.def("create_world", [] {
        return own(
            native::create_world_with(), WORLD,
            static_cast<void (*)(native::World*) noexcept>(native::destroy));
    });
    m.def(
        "clear_world",
        [](const py::capsule& handle) {
            if (!native::clear(get<native::World>(handle, WORLD)))
                throw std::bad_alloc{};
        },
        "world"_a);
    m.def(
        "reserve_world",
        [](const py::capsule& handle, usize count) {
            require(count < native::INVALID_ENTITY_INDEX,
                    "Invalid world or reserve count!");
            if (!native::reserve(get<native::World>(handle, WORLD), count))
                throw std::bad_alloc{};
        },
        "world"_a, "count"_a);
    m.def(
        "add_lidar",
        [](const py::capsule& handle, const Lidar& value) {
            auto* world      = get<native::World>(handle, WORLD);
            const auto lidar = view(value);
            (void)count_rays({&lidar, 1});
            auto pattern = create_pattern_with(MIMALLOC_ALLOCATOR);
            defer {
                destroy(&pattern);
            };
            const auto directions = lidar.pattern.directions;
            if (!nostd::try_reserve(&pattern.directions, directions.size))
                throw std::bad_alloc{};
            nostd::append(&pattern.directions, directions);
            const auto entity = native::add_lidar_entity(
                world, lidar.position, lidar.orientation, lidar.scale,
                lidar.distance, &pattern);
            if (!is_valid(entity)) throw std::bad_alloc{};
            return to_id(entity);
        },
        "world"_a, "lidar"_a);
    m.def(
        "add_mirror",
        [](const py::capsule& handle, const Mirror& value) {
            const auto entity = native::add_mirror_entity(
                get<native::World>(handle, WORLD), value.position,
                value.orientation, value.extent);
            if (!is_valid(entity)) throw std::bad_alloc{};
            return to_id(entity);
        },
        "world"_a, "mirror"_a);
    m.def(
        "add_meshes",
        [](const py::capsule& handle, nostd::Slice<const Mesh_Ref> values) {
            auto* world = get<native::World>(handle, WORLD);
            require(values.size < native::INVALID_ENTITY_INDEX,
                    "Invalid mesh entity arguments!");
            py::list scratch;
            const auto input =
                make_buffer<native::Mesh_Entity_Desc>(&scratch, values.size);
            const auto entities = make_buffer<Entity>(&scratch, values.size);
            const auto ids      = make_buffer<Id>(&scratch, values.size);
            for (usize i = 0; i < values.size; ++i) {
                input[i] = {from_id<native::Scene_Handle>(values[i].scene),
                            from_id<native::Mesh_Handle>(values[i].mesh)};
                require(is_valid(input[i].scene) && is_valid(input[i].mesh),
                        "Invalid mesh entity ID");
            }
            if (!native::add_mesh_entities(world, input, entities))
                throw std::bad_alloc{};
            for (usize i = 0; i < values.size; ++i) {
                ids[i] = to_id(entities[i]);
            }
            return to_numpy(ids);
        },
        "world"_a, "meshes"_a);
    m.def(
        "remove_entities",
        [](const py::capsule& handle, nostd::Slice<const Id> entities) {
            auto* world   = get<native::World>(handle, WORLD);
            usize removed = 0;
            for (const auto& id : entities) {
                removed +=
                    native::try_remove_entity(world, from_id<Entity>(id));
            }
            return removed;
        },
        "world"_a, "entities"_a);
    m.def(
        "remove_entities_of_type",
        [](const py::capsule& handle, u8 type) {
            auto* world = get<native::World>(handle, WORLD);
            if (type > static_cast<u8>(native::Entity_Type::MESH))
                return usize{0};
            return native::remove_entities_of_type(
                world, static_cast<native::Entity_Type>(type));
        },
        "world"_a, "type"_a);
    m.def(
        "set_pose",
        [](const py::capsule& handle, Id entity, native::Pose pose) {
            return native::try_set_pose(get<native::World>(handle, WORLD),
                                        from_id<Entity>(entity), pose);
        },
        "world"_a, "entity"_a, "pose"_a);
    m.def(
        "get_entity_type",
        [](const py::capsule& handle, Id entity) -> py::object {
            const auto result = native::try_get_entity_type(
                *get<native::World>(handle, WORLD), from_id<Entity>(entity));
            if (!result.exists) return py::none();
            return py::cast(static_cast<u8>(result.type));
        },
        "world"_a, "entity"_a);
    m.def(
        "get_pose",
        [](const py::capsule& handle, Id entity) -> py::object {
            const auto result = native::try_get_pose(
                *get<native::World>(handle, WORLD), from_id<Entity>(entity));
            if (!result.exists) return py::none();
            return py::cast(result.pose);
        },
        "world"_a, "entity"_a);
    m.def(
        "get_entity_count",
        [](const py::capsule& handle) {
            return native::get_entity_count(*get<native::World>(handle, WORLD));
        },
        "world"_a);
    m.def(
        "get_entity_count_of_type",
        [](const py::capsule& handle, u8 type) {
            const auto& world = *get<native::World>(handle, WORLD);
            if (type > static_cast<u8>(native::Entity_Type::MESH))
                return usize{0};
            return native::get_entity_count_of_type(
                world, static_cast<native::Entity_Type>(type));
        },
        "world"_a, "type"_a);
    m.def(
        "get_world_ray_count",
        [](const py::capsule& handle) {
            const auto& world = *get<native::World>(handle, WORLD);
            usize count       = 0;
            for (const auto& pattern : world.pattern_pool.dense) {
                count += pattern.directions.size;
            }
            return count;
        },
        "world"_a);
    m.def(
        "get_lidars",
        [](const py::capsule& handle) {
            const auto& world = *get<native::World>(handle, WORLD);
            py::list scratch;
            const auto lidars = make_buffer<argus::Lidar>(
                &scratch, native::get_entity_count_of_type(
                              world, native::Entity_Type::LIDAR));
            native::fill_lidars(world, lidars);
            return copy_lidars(lidars);
        },
        "world"_a);
    m.def(
        "get_mirrors",
        [](const py::capsule& handle) {
            const auto& world = *get<native::World>(handle, WORLD);
            py::list scratch;
            const auto mirrors = make_buffer<Mirror>(
                &scratch, native::get_entity_count_of_type(
                              world, native::Entity_Type::MIRROR));
            native::fill_mirrors(world, mirrors);
            return to_numpy(mirrors);
        },
        "world"_a);
}

}
