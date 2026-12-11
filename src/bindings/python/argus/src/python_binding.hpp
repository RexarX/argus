#pragma once

#include <numpy_binding.hpp>
#include <validation.hpp>

#include <argus/allocator.hpp>
#include <argus/error.hpp>
#include <argus/lidar.hpp>
#include <argus/math.hpp>
#include <argus/types.hpp>

#ifdef ARGUS_ENABLE_SIM
#include <argus/sim/scene/manager.hpp>
#include <argus/sim/scene/scene.hpp>
#endif

#include <nostd/mem/allocator.hpp>
#include <nostd/slice.hpp>
#include <nostd/types.hpp>

#include <pybind11/cast.h>
#include <pybind11/conduit/wrap_include_python_h.h>
#include <pybind11/gil.h>
#include <pybind11/numpy.h>
#include <pybind11/pybind11.h>
#include <pybind11/pytypes.h>

#include <exception>
#include <new>
#include <utility>

namespace argus::python {

namespace py = pybind11;

struct Mesh {
    py::array vertices;
    py::array triangles;
};

struct Lidar {
    py::array directions;
    Float3 position;
    Orientation orientation;
    float scale    = 1.0f;
    float distance = 0.0f;
};

inline Mesh_View view(const Mesh& value) {
    return {get_numpy_slice<Float3>(value.vertices),
            get_numpy_slice<Uint3>(value.triangles)};
}

inline argus::Lidar view(const Lidar& value) {
    return {{get_numpy_slice<Float3>(value.directions)},
            value.position,
            value.orientation,
            value.scale,
            value.distance};
}

template <typename T>
auto make_buffer(py::list* owners, usize count) -> nostd::Slice<T> {
    if (count == 0) return {};
    auto* data =
        nostd::allocate_array_uninitialized<T>(MIMALLOC_ALLOCATOR, count);
    if (data == nullptr) throw std::bad_alloc{};
    owners->append(own_buffer(data));
    for (usize i = 0; i < count; ++i) {
        data[i] = {};
    }
    return {data, count};
}

template <typename T, typename Record>
void bind_array(py::class_<Record>* binding, const char* name,
                py::array Record::* member) {
    binding->def_property(
        name,
        [member](const Record& value) {
            return to_numpy(get_numpy_slice<T>(value.*member));
        },
        [member](Record& value, const py::array& source) {
            value.*member = snapshot_numpy<T>(source);
        });
}

inline py::tuple read_sequence(const py::iterable& source) {
    if (PyUnicode_Check(source.ptr()) || PyBytes_Check(source.ptr()) ||
        PyDict_Check(source.ptr())) {
        throw py::type_error("Expected a sequence of Argus objects!");
    }
    return py::tuple(source);
}

template <typename T>
const T& read_item(py::handle value) {
    if (!py::isinstance<T>(value)) {
        throw py::type_error("Unexpected type in Argus sequence!");
    }
    return value.cast<const T&>();
}

template <typename T>
py::tuple snapshot_sequence(const py::iterable& source) {
    const auto values = read_sequence(source);
    py::tuple result(values.size());
    for (usize i = 0; i < values.size(); ++i) {
        result[i] = py::cast(T(read_item<T>(values[i])));
    }
    return result;
}

template <typename T, typename Record>
void bind_sequence(py::class_<Record>* binding, const char* name,
                   py::tuple Record::* member) {
    binding->def_property(
        name,
        [member](const Record& value) {
            return py::list(snapshot_sequence<T>(value.*member));
        },
        [member](Record& value, const py::iterable& source) {
            value.*member = snapshot_sequence<T>(source);
        });
}

inline void retain_arrays(py::list* owners, const Mesh& value) {
    owners->append(value.vertices);
    owners->append(value.triangles);
}

inline void retain_arrays(py::list* owners, const Lidar& value) {
    owners->append(value.directions);
}

template <typename Out, typename In>
auto make_views(py::list* owners, const py::iterable& source)
    -> nostd::Slice<Out> {
    const auto values = read_sequence(source);
    const auto result = make_buffer<Out>(owners, values.size());
    for (usize i = 0; i < result.size; ++i) {
        const auto& value = read_item<In>(values[i]);
        retain_arrays(owners, value);
        result[i] = view(value);
    }
    return result;
}

inline py::list copy_lidars(nostd::Slice<const argus::Lidar> input) {
    const auto count = input.size;
    py::list result(count);
    for (usize i = 0; i < count; ++i) {
        const auto& value = input[i];
        result[i] =
            py::cast(Lidar{to_numpy(value.pattern.directions), value.position,
                           value.orientation, value.scale, value.distance});
    }
    return result;
}

inline void check(Error status) {
    if (status == Error::NONE) return;
    if (status == Error::OUT_OF_MEMORY) throw std::bad_alloc{};
    const char* message = last_error_message().data;
    if (message == nullptr || *message == '\0')
        message = "Argus operation failed";
    if (status == Error::UNSUPPORTED) {
        PyErr_SetString(PyExc_NotImplementedError, message);
        throw py::error_already_set{};
    }
    throw py::value_error(message);
}

// A synchronous call owns its exception state until all dispatch jobs finish.
inline thread_local std::exception_ptr* callback_error = nullptr;

inline void save_callback_error() noexcept {
    if (callback_error != nullptr && !*callback_error) {
        *callback_error = std::current_exception();
    }
}

template <typename Function>
auto run(Function call) {
    std::exception_ptr error;
    auto* previous = callback_error;
    callback_error = &error;
    decltype(call()) result{};
    {
        py::gil_scoped_release release;
        result = call();
    }
    callback_error = previous;
    if (error) std::rethrow_exception(error);
    check(result.error);
    return result;
}

template <typename T>
T checked(Result<T> result) {
    check(result.error);
    return result.value;
}

inline void require(bool valid, const char* message) {
    if (!valid) throw py::value_error(message);
}

inline void validate_mesh(const Mesh_View& mesh) {
    if (const auto* message = binding::mesh_error(mesh)) {
        throw py::value_error(message);
    }
}

inline usize count_rays(nostd::Slice<const argus::Lidar> lidars,
                        bool validate_directions = true) {
    usize total = 0;
    for (const auto& lidar : lidars) {
        const auto directions = lidar.pattern.directions;
        require(directions.size <= nostd::USIZE_MAX - total,
                "Invalid LiDAR pattern size!");
        total += directions.size;
        if (validate_directions) {
            for (const auto& direction : directions) {
                require(binding::unit_direction(direction),
                        "LiDAR directions must be unit vectors!");
            }
        }
    }
    return total;
}

inline void clear_misses(nostd::Slice<Hit> hits) {
    for (auto& hit : hits) {
        if (!hit.hit) hit = {};
    }
}

template <typename T>
py::capsule own_state(T* state) {
    auto* capsule = PyCapsule_New(state, nullptr, [](PyObject* object) {
        delete static_cast<T*>(PyCapsule_GetPointer(object, nullptr));
    });
    if (capsule == nullptr) {
        delete state;
        throw py::error_already_set{};
    }
    return py::reinterpret_steal<py::capsule>(capsule);
}

template <typename T>
struct Owner {
    T value;
    void (*destroy)(T*) noexcept;
    py::object parent;
    py::object data;
};

template <typename T>
py::capsule own(T value, const char* name, void (*destroy)(T*) noexcept,
                py::object parent = {}, py::object data = {}) {
    auto* storage = new (std::nothrow)
        Owner<T>{value, destroy, std::move(parent), std::move(data)};
    if (storage == nullptr) {
        destroy(&value);
        throw std::bad_alloc{};
    }
    auto* capsule = PyCapsule_New(storage, name, [](PyObject* object) {
        auto* storage = static_cast<Owner<T>*>(
            PyCapsule_GetPointer(object, PyCapsule_GetName(object)));
        storage->destroy(&storage->value);
        delete storage;
    });
    if (capsule == nullptr) {
        destroy(&storage->value);
        delete storage;
        throw py::error_already_set{};
    }
    return py::reinterpret_steal<py::capsule>(capsule);
}

template <typename T>
Owner<T>* owner(const py::capsule& value, const char* name) {
    auto* pointer =
        static_cast<Owner<T>*>(PyCapsule_GetPointer(value.ptr(), name));
    if (pointer == nullptr) throw py::error_already_set{};
    return pointer;
}

template <typename T>
T* get(const py::capsule& value, const char* name) {
    return &owner<T>(value, name)->value;
}

#ifdef ARGUS_ENABLE_SIM
template <typename Handle>
Id to_id(Handle value) {
    return is_valid(value) ? Id{value.index, value.generation} : Id{};
}

template <typename Handle>
Handle from_id(Id value) {
    return {value.index, value.generation};
}

inline constexpr const char* INSTANCE = "argus.sim.Instance";
inline constexpr const char* SCENE    = "argus.sim.Scene";

struct Scene_Handle {
    argus::sim::Scene value;
    const argus::sim::Scene_Manager* manager = nullptr;
    argus::sim::Scene_Handle id;
};

inline argus::sim::Scene get_scene(const py::capsule& handle) {
    const auto& scene = *get<Scene_Handle>(handle, SCENE);
    const auto value  = scene.manager == nullptr
                            ? scene.value
                            : argus::sim::get_accel(*scene.manager, scene.id);
    require(argus::sim::is_valid(value),
            "No committed acceleration structure!");
    return value;
}

inline void destroy_scene(Scene_Handle* scene) noexcept {
    if (scene->manager == nullptr) argus::sim::destroy(scene->value);
}
#endif

}
