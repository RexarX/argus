#include "algo_bindings.hpp"

#ifdef ARGUS_ENABLE_SCENE_PLACEMENT

#include <numpy_binding.hpp>
#include <python_binding.hpp>
#include <scene_config_binding.hpp>

#include <argus/allocator.hpp>
#include <argus/optimize.hpp>
#include <argus/placement.hpp>
#include <argus/scene_config.hpp>
#include <argus/scene_placement.hpp>
#include <argus/sim/instance.hpp>
#include <argus/types.hpp>

#include <nostd/array.hpp>
#include <nostd/defer.hpp>
#include <nostd/spin_lock.hpp>
#include <nostd/thread.hpp>
#include <nostd/types.hpp>

#include <pybind11/cast.h>
#include <pybind11/conduit/wrap_include_python_h.h>
#include <pybind11/pybind11.h>
#include <pybind11/pytypes.h>

#include <utility>

namespace argus::python::algo {

namespace {

constexpr const char* PREPARED_SCENE = "argus.Prepared_Scene";

struct Scene_Options {
    py::tuple settings;
    py::list buffers;
    py::object rule;
    py::object dispatcher;
    nostd::Spin_Lock lock;
    argus::detail::Search_Pool pool;
};

Scene_Options* lock_scene(const Owner<Prepared_Scene*>& storage) {
    auto* options = static_cast<Scene_Options*>(
        PyCapsule_GetPointer(storage.data.ptr(), nullptr));
    if (!nostd::try_lock(&options->lock)) {
        throw py::value_error("Prepared scene is already solving!");
    }
    return options;
}

}

void bind_prepared_scene(py::module_& m) {
    using namespace py::literals;
    m.def(
        "prepare_scene",
        [](const py::capsule& config, const py::capsule& instance,
           const py::iterable& values, nostd::usize scratch_words,
           u8 max_bounces, py::object rule, py::object dispatcher) {
            auto* state =
                new Scene_Options{snapshot_sequence<Metric_Term>(values),
                                  py::list(),
                                  std::move(rule),
                                  std::move(dispatcher),
                                  {},
                                  {}};
            const auto lifetime = own_state(state);
            const auto& scene   = *get<Scene_Config>(config, common::SCENE_CONFIG);
            usize lidar_count   = 0;
            for (const auto& device : scene.devices) {
                lidar_count += device.config.kind == Scene_Device_Kind::LIDAR;
            }
            const auto terms = make_terms(&state->buffers, state->settings,
                                          lidar_count, &scratch_words);
            const bool native = state->dispatcher.is_none();
            if (native) {
                const auto width = argus::detail::get_search_batch_width(
                    scene.search.batch_size, scene.search.evaluations);
                const auto workers = scene.search.worker_count;
                const auto cores = workers == 0 ? nostd::get_core_count() : 0u;
                state->pool.workers =
                    argus::detail::get_search_worker_count(workers, width, cores);
            }
            const Scene_Prepare_Options options{
                terms,
                scratch_words,
                max_bounces,
                state->rule.is_none() ? nullptr : constraint,
                state->rule.ptr(),
                native ? dispatch_native : dispatch,
                native ? static_cast<void*>(&state->pool)
                       : static_cast<void*>(&state->dispatcher)};
            const auto result = checked(argus::prepare_scene(
                scene, *get<argus::sim::Instance>(instance, INSTANCE),
                options));
            return own(
                result, PREPARED_SCENE,
                +[](Prepared_Scene** value) noexcept {
                    argus::destroy(*value);
                },
                instance, lifetime);
        },
        "config"_a, "instance"_a, "terms"_a = py::list(), "scratch_words"_a = 0,
        "max_bounces"_a = 1, "constraint"_a = py::none(),
        "dispatch"_a = py::none());
    m.def(
        "optimize_scene",
        [](const py::capsule& handle) {
            auto* storage = owner<Prepared_Scene*>(handle, PREPARED_SCENE);
            auto* options = lock_scene(*storage);
            defer {
                argus::detail::destroy(&options->pool);
                nostd::unlock(&options->lock);
            };
            Placement_Report report{};
            const auto result = run(
                [&] { return argus::optimize_scene(storage->value, &report); });
            return py::make_tuple(result.value, report);
        },
        "scene"_a);
    m.def(
        "apply_scene_winner",
        [](const py::capsule& config, const py::capsule& handle) {
            auto* storage = owner<Prepared_Scene*>(handle, PREPARED_SCENE);
            auto* options = lock_scene(*storage);
            defer {
                nostd::unlock(&options->lock);
            };
            check(argus::apply_scene_winner(
                      get<Scene_Config>(config, common::SCENE_CONFIG), *storage->value)
                      .error);
        },
        "config"_a, "scene"_a);
    m.def(
        "get_scene_geometry",
        [](const py::capsule& handle) {
            const auto* scene   = *get<Prepared_Scene*>(handle, PREPARED_SCENE);
            const auto geometry = argus::get_scene_geometry(*scene);
            return Mesh{to_numpy(geometry.vertices),
                        to_numpy(geometry.triangles)};
        },
        "scene"_a);
    m.def(
        "get_scene_winner",
        [](const py::capsule& handle) {
            auto* storage = owner<Prepared_Scene*>(handle, PREPARED_SCENE);
            auto* options = lock_scene(*storage);
            defer {
                nostd::unlock(&options->lock);
            };
            const auto poses = argus::get_scene_winner(*storage->value);
            return py::make_tuple(copy_lidars(poses.lidars), poses.mirrors,
                                  poses.lidar_rotations,
                                  poses.mirror_rotations);
        },
        "scene"_a);
}

}

#endif
