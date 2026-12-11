#include <numpy_binding.hpp>
#include <python_binding.hpp>
#include <validation.hpp>
#include "algo_bindings.hpp"

#include <argus/allocator.hpp>
#include <argus/context.hpp>
#include <argus/coverage.hpp>
#include <argus/error.hpp>
#include <argus/lidar.hpp>
#include <argus/math.hpp>
#include <argus/types.hpp>

#include <nostd/algorithm.hpp>
#include <nostd/checked.hpp>
#include <nostd/math.hpp>
#include <nostd/slice.hpp>
#include <nostd/types.hpp>

#include <pybind11/cast.h>
#include <pybind11/conduit/wrap_include_python_h.h>
#include <pybind11/gil.h>
#include <pybind11/numpy.h>
#include <pybind11/pybind11.h>
#include <pybind11/pytypes.h>

#include <utility>

namespace argus::python::algo {

namespace {

constexpr const char* SURFACE = "argus.Surface";

py::tuple surface_data(const Surface& value) {
    return py::make_tuple(
        to_numpy(nostd::Slice<const u32>{value.voxels.data, value.voxels.size}),
        to_numpy(nostd::Slice<const f32>{value.area.data, value.area.size}));
}

py::dict eval_value(const Eval& eval) {
    py::dict output;
    output["lidars"]  = copy_lidars(eval.lidars);
    output["hits"]    = to_numpy(eval.hits);
    output["scratch"] = to_numpy(eval.scratch);
    output["surface"] = eval.surface == nullptr
                            ? py::object(py::none())
                            : py::object(surface_data(*eval.surface));
    return output;
}

bool filter_hit(const Hit& hit, void* user) noexcept {
    py::gil_scoped_acquire acquire;
    try {
        if (callback_error != nullptr && *callback_error) return false;
        return py::handle(static_cast<PyObject*>(user))(Hit{hit}).cast<bool>();
    } catch (...) {
        save_callback_error();
        return false;
    }
}

f32 metric(const Eval& eval, void* user) noexcept {
    py::gil_scoped_acquire acquire;
    try {
        return py::handle(static_cast<PyObject*>(user))(eval_value(eval))
            .cast<f32>();
    } catch (...) {
        save_callback_error();
        return nostd::F32_NAN;
    }
}

void combine(const Eval& eval, const argus::Coverage& config,
             nostd::Slice<u64> masks, nostd::Slice<f32> fractions) noexcept {
    py::gil_scoped_acquire acquire;
    try {
        const auto result =
            py::handle(static_cast<PyObject*>(config.combine_user))(
                eval_value(eval), masks.size, fractions.size);
        if (!py::isinstance<py::sequence>(result)) {
            throw py::cast_error("Combiner must return masks and fractions!");
        }
        const auto arrays = py::reinterpret_borrow<py::sequence>(result);
        if (arrays.size() != 2) {
            throw py::cast_error("Combiner must return masks and fractions!");
        }
        const auto mask_array     = from_numpy<u64>(arrays[0]);
        const auto fraction_array = from_numpy<float>(arrays[1]);
        if (!mask_array || !fraction_array) {
            throw py::cast_error(
                "Combiner arrays have an invalid dtype or shape!");
        }
        if (static_cast<usize>(mask_array.shape(0)) != masks.size ||
            static_cast<usize>(fraction_array.shape(0)) != fractions.size) {
            throw py::value_error(
                "Combiner must return the requested mask and fraction counts!");
        }
        copy_numpy(mask_array.dtype(), masks.data, mask_array.data(),
                   masks.size, sizeof(u64));
        copy_numpy(fraction_array.dtype(), fractions.data,
                   fraction_array.data(), fractions.size, sizeof(float));
    } catch (...) {
        save_callback_error();
    }
}

argus::Coverage view(const Coverage& value) {
    return {value.grid,
            get_numpy_slice<u32>(value.targets),
            get_numpy_slice<f32>(value.area),
            get_numpy_slice<u8>(value.groups),
            get_numpy_slice<f32>(value.group_weights),
            value.accept.is_none() ? nullptr : filter_hit,
            value.accept.ptr(),
            value.combine.is_none() ? nullptr : combine,
            value.combine.ptr()};
}

void validate_grid(const Grid& grid) {
    u32 plane = 0, volume = 0;
    const auto dims = grid.dims;
    require(binding::finite(grid.min) && nostd::isfinite(grid.voxel) &&
                grid.voxel > 0.0f &&
                (dims.x == 0 || dims.y == 0 || dims.z == 0 ||
                 (nostd::try_multiply(&plane, dims.x, dims.y) &&
                  nostd::try_multiply(&volume, plane, dims.z))),
            "Invalid voxel grid!");
}

usize checked_scratch_words(usize targets, usize groups) {
    const auto rows = groups / 64u + (groups % 64u != 0);
    require(rows == 0 || targets <= nostd::USIZE_MAX / rows,
            "Coverage scratch size overflow!");
    return targets * rows;
}

void validate_coverage(const argus::Coverage& config, usize lidars,
                       Metric kind) {
    validate_grid(config.grid);
    require(
        config.group_weights.size <= 256u &&
            (kind == Metric::HIT_DENSITY_CV || config.groups.size == lidars) &&
            (kind != Metric::BLIND_AREA ||
             config.area.size == config.targets.size),
        "Invalid coverage configuration");
    for (const auto group : config.groups) {
        require(group < config.group_weights.size, "Invalid lidar group");
    }
    for (usize i = 1; i < config.targets.size; ++i) {
        require(config.targets[i - 1] < config.targets[i],
                "Expected sorted unique voxel IDs");
    }
}

template <Term::Function Function>
f32 coverage_score(const Eval& eval, void* user) noexcept {
    const auto& config = *static_cast<const argus::Coverage*>(user);
    auto input         = eval;
    if constexpr (Function != hit_density_cv_metric) {
        input.scratch.size = argus::scratch_words(config.targets.size,
                                                  config.group_weights.size);
    }
    const auto value = Function(input, user);
    if (config.accept != nullptr || config.combine != nullptr) {
        py::gil_scoped_acquire acquire;
        if (callback_error != nullptr && *callback_error) return nostd::F32_NAN;
    }
    return value;
}

}

auto make_terms(py::list* owners, const py::tuple& settings, usize lidar_count,
                usize* scratch_words) -> nostd::Slice<Term> {
    const auto coverage = make_buffer<argus::Coverage>(owners, settings.size());
    const auto result   = make_buffer<Term>(owners, settings.size());
    for (usize i = 0; i < result.size; ++i) {
        const auto& term = read_item<Metric_Term>(settings[i]);
        require(
            nostd::isfinite(term.weight) && term.kind <= Metric::CUSTOM_METRIC,
            "Invalid metric or weight!");
        if (term.kind == Metric::CUSTOM_METRIC) {
            require(!term.callback.is_none(), "Missing metric callback!");
            result[i] = {metric, term.callback.ptr(), term.weight};
            continue;
        }
        auto& config = coverage[i];
        config       = view(term.coverage);
        validate_coverage(config, lidar_count, term.kind);
        Term::Function function = coverage_score<hit_density_cv_metric>;
        if (term.kind != Metric::HIT_DENSITY_CV) {
            *scratch_words =
                nostd::max(*scratch_words,
                           checked_scratch_words(config.targets.size,
                                                 config.group_weights.size));
            function = term.kind == Metric::COVERAGE
                           ? coverage_score<coverage_metric>
                           : coverage_score<blind_area_metric>;
        }
        result[i] = {function, &config, term.weight};
    }
    return result;
}

void bind_coverage(py::module_& m) {
    using namespace py::literals;

    m.attr("COVERAGE")       = static_cast<int>(Metric::COVERAGE);
    m.attr("BLIND_AREA")     = static_cast<int>(Metric::BLIND_AREA);
    m.attr("HIT_DENSITY_CV") = static_cast<int>(Metric::HIT_DENSITY_CV);
    m.attr("CUSTOM_METRIC")  = static_cast<int>(Metric::CUSTOM_METRIC);

    py::class_<Grid>(m, "Grid")
        .def(py::init<Float3, float, Uint3>(), "min"_a, "voxel"_a, "dims"_a)
        .def_readwrite("min", &Grid::min)
        .def_readwrite("voxel", &Grid::voxel)
        .def_readwrite("dims", &Grid::dims);
    auto coverage = py::class_<Coverage>(m, "Coverage");
    coverage
        .def(py::init([](Grid grid, const py::array& targets,
                         const py::array& area, const py::array& groups,
                         const py::array& weights, py::object accept,
                         py::object combine) {
                 return Coverage{grid,
                                 snapshot_numpy<u32>(targets),
                                 snapshot_numpy<float>(area),
                                 snapshot_numpy<u8>(groups),
                                 snapshot_numpy<float>(weights),
                                 std::move(accept),
                                 std::move(combine)};
             }),
             "grid"_a, "targets"_a, "area"_a, "groups"_a, "group_weights"_a,
             "accept"_a = py::none(), "combine"_a = py::none())
        .def_readwrite("grid", &Coverage::grid)
        .def_readwrite("accept", &Coverage::accept)
        .def_readwrite("combine", &Coverage::combine);
    bind_array<u32>(&coverage, "targets", &Coverage::targets);
    bind_array<float>(&coverage, "area", &Coverage::area);
    bind_array<u8>(&coverage, "groups", &Coverage::groups);
    bind_array<float>(&coverage, "group_weights", &Coverage::group_weights);
    py::class_<Metric_Term>(m, "Term")
        .def(py::init([](u8 kind, Coverage coverage, float weight) {
                 return Metric_Term{static_cast<Metric>(kind),
                                    std::move(coverage), py::none(), weight};
             }),
             "metric"_a, "coverage"_a, "weight"_a = 1.0f)
        .def(py::init([](py::function callback, float weight) {
                 return Metric_Term{
                     Metric::CUSTOM_METRIC, {}, std::move(callback), weight};
             }),
             "callback"_a, "weight"_a = 1.0f)
        .def_readwrite("weight", &Metric_Term::weight);

    m.def(
        "try_get_voxel_id",
        [](Grid grid, Float3 point, Float3 normal) -> py::object {
            validate_grid(grid);
            const auto result = argus::try_get_voxel_id(grid, point, normal);
            if (result.exists) return py::cast(result.id);
            return py::none();
        },
        "grid"_a, "point"_a, "normal"_a = Float3{});
    m.def(
        "surface_voxels",
        [](Mesh mesh, Grid grid) {
            const auto input = view(mesh);
            validate_mesh(input);
            const auto result = run([&] {
                return argus::surface_voxels({MIMALLOC_ALLOCATOR}, input, grid);
            });
            return own(
                result.value, SURFACE,
                static_cast<void (*)(Surface*) noexcept>(argus::destroy));
        },
        "mesh"_a, "grid"_a);
    m.def(
        "get_surface",
        [](const py::capsule& surface) {
            return surface_data(*get<Surface>(surface, SURFACE));
        },
        "surface"_a, "Return copies of the surface voxel IDs and areas.");
    m.def("scratch_words", &checked_scratch_words, "targets"_a, "groups"_a);
    m.def(
        "combine_union",
        [](Coverage settings, const py::iterable& lidars,
           nostd::Slice<const Hit> hits) {
            py::list scratch;
            const auto config = view(settings);
            const auto input =
                make_views<argus::Lidar, Lidar>(&scratch, lidars);
            require(count_rays(input) == hits.size,
                    "Hit count must equal the number of lidar rays");
            validate_coverage(config, input.size, Metric::COVERAGE);
            const Eval eval{input, hits, nullptr, {}};
            const auto masks = make_buffer<u64>(
                &scratch, checked_scratch_words(config.targets.size,
                                                config.group_weights.size));
            const auto fractions =
                make_buffer<f32>(&scratch, config.group_weights.size);
            run([&]() -> Result<void> {
                argus::combine_union(eval, config, masks, fractions);
                return {};
            });
            return py::make_tuple(masks, fractions);
        },
        "coverage"_a, "lidars"_a, "hits"_a,
        "Return (voxel masks, unweighted group coverage fractions).");
    m.def(
        "score",
        [](const py::iterable& values, const py::iterable& lidars,
           nostd::Slice<const Hit> hits, py::object surface,
           nostd::usize scratch_words) {
            py::list storage;
            const auto settings = snapshot_sequence<Metric_Term>(values);
            const auto input =
                make_views<argus::Lidar, Lidar>(&storage, lidars);
            require(count_rays(input) == hits.size,
                    "Hit count must equal the number of lidar rays");
            const auto terms =
                make_terms(&storage, settings, input.size, &scratch_words);
            const auto scratch = make_buffer<u64>(&storage, scratch_words);
            const auto* voxels =
                surface.is_none()
                    ? nullptr
                    : get<Surface>(surface.cast<py::capsule>(), SURFACE);
            const Eval eval{input, hits, voxels, scratch};
            const auto result = run([&]() -> Result<f32> {
                return {.value = argus::score(terms, eval)};
            });
            require(nostd::isfinite(result.value),
                    "Expected a finite metric score");
            return result.value;
        },
        "terms"_a, "lidars"_a, "hits"_a, "surface"_a = py::none(),
        "scratch_words"_a = 0,
        "Return the weighted metric sum. Custom metrics receive a dict with "
        "lidars, hits, surface, and scratch.");
}

}
