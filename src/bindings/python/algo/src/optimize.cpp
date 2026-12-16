#include <numpy_binding.hpp>
#include <python_binding.hpp>
#include "algo_bindings.hpp"

#include <argus/bound.hpp>
#include <argus/error.hpp>
#include <argus/optimize.hpp>
#include <argus/workspace.hpp>

#include <nostd/algorithm.hpp>
#include <nostd/defer.hpp>
#include <nostd/slice.hpp>
#include <nostd/types.hpp>

#include <pybind11/cast.h>
#include <pybind11/gil.h>
#include <pybind11/pybind11.h>
#include <pybind11/pytypes.h>

#include <atomic>
#include <exception>
#include <new>

namespace argus::python::algo {

namespace {

auto objective(nostd::Slice<const f32> input, Workspace* workspace) noexcept
    -> Result<Candidate_Score> {
    py::gil_scoped_acquire acquire;
    try {
        const auto& callback =
            *static_cast<const py::function*>(workspace->user);
        const py::object value = callback(to_numpy(input));
        if (value.is_none()) return {};
        return {.value = {value.cast<f32>(), true}};
    } catch (...) {
        save_callback_error();
        return {.error = Error::INVALID};
    }
}

struct Dispatch_Batch {
    Search_Job job;
    void* context;
    std::exception_ptr* error;
    // Admission and the per-index claims are serialized by the Python GIL.
    nostd::Slice<u8> started;
    bool active = true;
    std::atomic<usize> running{0};
};

}

Error dispatch(void* opaque, usize count, Search_Job job,
               void* context) noexcept {
    py::gil_scoped_acquire acquire;
    Dispatch_Batch* batch = nullptr;
    py::capsule lifetime;
    py::object started_owner;
    Error result = Error::NONE;
    try {
        auto* state = new Dispatch_Batch{};
        lifetime    = own_state(state);
        py::list owners;
        state->started = make_buffer<u8>(&owners, count);
        started_owner  = owners;
        batch          = state;
        batch->job     = job;
        batch->context = context;
        batch->error   = callback_error;
        auto evaluate  = py::cpp_function([batch, lifetime](usize index) {
            if (!batch->active || index >= batch->started.size ||
                batch->started[index] != 0) {
                throw py::value_error(
                    "Search job expired, duplicated, or out of range!");
            }
            batch->started[index] = 1;
            batch->running.fetch_add(1, std::memory_order_relaxed);

            auto* previous = callback_error;
            callback_error = batch->error;
            {
                py::gil_scoped_release release;
                batch->job(batch->context, index);
                if (batch->running.fetch_sub(1, std::memory_order_acq_rel) ==
                    1) {
                    batch->running.notify_one();
                }
            }
            callback_error = previous;
        });
        (*static_cast<const py::object*>(opaque))(count, evaluate);
    } catch (...) {
        save_callback_error();
        result = Error::INVALID;
    }
    if (batch) {
        batch->active = false;
        auto running  = batch->running.load(std::memory_order_acquire);
        if (running != 0) {
            // Admitted jobs may need the GIL to finish their callbacks.
            py::gil_scoped_release release;
            do {
                batch->running.wait(running, std::memory_order_acquire);
                running = batch->running.load(std::memory_order_acquire);
            } while (running != 0);
        }
        if (nostd::contains(batch->started.data, batch->started.size, 0u)) {
            result = Error::INVALID;
        }
        batch->started = {};
    }
    return result;
}

Error dispatch_native(void* pool, usize count, Search_Job job,
                      void* context) noexcept {
    struct Batch {
        Search_Job job;
        void* context             = nullptr;
        std::exception_ptr* error = nullptr;
    };
    Batch batch = {.job = job, .context = context, .error = callback_error};
    return argus::detail::dispatch_pool(
        pool, count,
        [](void* data, usize index) noexcept {
            const auto& batch = *static_cast<const Batch*>(data);
            auto* previous    = callback_error;
            callback_error    = batch.error;
            batch.job(batch.context, index);
            callback_error = previous;
        },
        &batch);
}

Search_Options options_for(Search_Options options,
                           nostd::Slice<const usize> bins,
                           py::object* dispatcher,
                           argus::detail::Search_Pool* pool) {
    require(options.concurrency != 0 &&
                options.method <= Search_Method::ADAPTIVE_HYBRID,
            "Invalid search options!");
    options.bins = bins;
    if (dispatcher->is_none()) {
        const auto width = argus::detail::get_search_batch_width(
            options.concurrency, options.evaluations);
        argus::detail::use_search_pool(&options, pool, width);
        options.dispatch = dispatch_native;
    } else {
        options.dispatch      = dispatch;
        options.dispatch_user = dispatcher;
    }
    return options;
}

void bind_optimize(py::module_& m) {
    using namespace py::literals;

    m.attr("DIFFERENTIAL_EVOLUTION") =
        static_cast<int>(Search_Method::DIFFERENTIAL_EVOLUTION);
    m.attr("HYBRID") = static_cast<int>(Search_Method::HYBRID);
    m.attr("RANDOM") = static_cast<int>(Search_Method::RANDOM);
    m.attr("ADAPTIVE_HYBRID") =
        static_cast<int>(Search_Method::ADAPTIVE_HYBRID);

    py::class_<Bound>(m, "Bound")
        .def(py::init<float, float>(), "min"_a, "max"_a)
        .def_readwrite("min", &Bound::min)
        .def_readwrite("max", &Bound::max);
    py::class_<Search_Options>(m, "SearchOptions")
        .def(py::init([] { return Search_Options{}; }))
        .def_readwrite("seed", &Search_Options::seed)
        .def_readwrite("evaluations", &Search_Options::evaluations)
        .def_readwrite("population", &Search_Options::population)
        .def_readwrite("mutation", &Search_Options::mutation)
        .def_readwrite("crossover", &Search_Options::crossover)
        .def_property(
            "method",
            [](const Search_Options& value) {
                return static_cast<u8>(value.method);
            },
            [](Search_Options& value, u8 method) {
                value.method = static_cast<Search_Method>(method);
            })
        .def_readwrite("concurrency", &Search_Options::concurrency)
        .def_readwrite("worker_count", &Search_Options::worker_count);

    m.def(
        "optimize",
        [](nostd::Slice<const Bound> bounds, py::function callback,
           nostd::Slice<float> params, Search_Options settings,
           nostd::Slice<const usize> bins, py::object dispatcher) {
            if (params.size != bounds.size)
                throw py::value_error("Parameter and bound counts differ!");
            argus::detail::Search_Pool pool;
            defer {
                argus::detail::destroy(&pool);
            };
            const auto options =
                options_for(settings, bins, &dispatcher, &pool);
            const auto lanes = argus::detail::get_search_batch_width(
                options.concurrency, options.evaluations);
            py::list storage;
            const auto workspaces = make_buffer<Workspace>(&storage, lanes);
            for (auto& workspace : workspaces) {
                workspace.user = &callback;
            }
            const auto result = run([&] {
                return argus::optimize(bounds, objective, workspaces, params,
                                       options);
            });
            return py::make_tuple(params, result.value);
        },
        "bounds"_a, "objective"_a, "params"_a, "options"_a = Search_Options{},
        "bins"_a = nostd::Slice<const usize>{}, "dispatch"_a = py::none(),
        "Maximize an objective. Return (parameters, score). An objective may "
        "return None to reject a candidate.");
}

}
