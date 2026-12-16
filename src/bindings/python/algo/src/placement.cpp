#include "algo_bindings.hpp"

#ifdef ARGUS_ENABLE_SIM
#include <numpy_binding.hpp>
#include <python_binding.hpp>

#include <argus/bound.hpp>
#include <argus/coverage.hpp>
#include <argus/error.hpp>
#include <argus/lidar.hpp>
#include <argus/math.hpp>
#include <argus/mirror.hpp>
#include <argus/optimize.hpp>
#include <argus/placement.hpp>
#include <argus/sim/scan.hpp>
#include <argus/target.hpp>
#include <argus/types.hpp>
#include <argus/workspace.hpp>

#include <nostd/defer.hpp>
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

struct Problem {
    py::capsule scene;
    py::array targets;
    py::tuple terms;
    usize scratch_words = 0;
    u8 max_bounces      = 0;
};

struct Collision_Mesh {
    Mesh mesh;
    bool solid = false;
};

struct Collider {
    u8 kind = static_cast<u8>(Collider_Kind::AUTOMATIC);
    Float3 center;
    Float3 half_extent;
    float radius = 0.0f;
    Collision_Mesh geometry;
};

struct Mount {
    usize obstacle = 0;
    py::array faces;
    Float3 attachment;
    Bound origin_bounds[3] = {};
    bool limit_origin[3]   = {};
    float u                = 0.0f;
    float v                = 0.0f;
    bool sliding           = false;
    bool align             = true;
};

struct Placement_Setting {
    u8 subject = static_cast<u8>(Subject::LIDAR);
    u32 index  = 0;
    Collider collider;
    py::object mount = py::none();
    py::array limits;
    usize initial_face = 0;
};

struct Placement_Setup {
    py::tuple settings;
    py::tuple obstacles;
    py::object constraint = py::none();
    bool check_collisions = true;
};

}

auto constraint(const Placement_Poses& poses, void* user) noexcept
    -> Result<bool> {
    py::gil_scoped_acquire acquire;
    try {
        return {.value = py::handle(static_cast<PyObject*>(user))(
                             copy_lidars(poses.lidars), to_numpy(poses.mirrors),
                             to_numpy(poses.lidar_rotations),
                             to_numpy(poses.mirror_rotations))
                             .cast<bool>()};
    } catch (...) {
        save_callback_error();
        return {.error = Error::INVALID};
    }
}

namespace {

argus::Collision_Mesh collision_view(const Collision_Mesh& value) {
    const auto mesh = view(value.mesh);
    validate_mesh(mesh);
    return {mesh, value.solid};
}

argus::Collider collider_view(const Collider& value) {
    require(value.kind <= static_cast<u8>(Collider_Kind::MESH),
            "Invalid placement collider!");
    return {static_cast<Collider_Kind>(value.kind), value.center,
            value.half_extent, value.radius, collision_view(value.geometry)};
}

argus::Placement_Setup make_placement(py::list* owners,
                                      const Placement_Setup& input) {
    const auto mounts =
        make_buffer<Surface_Mount>(owners, input.settings.size());
    const auto devices =
        make_buffer<argus::Placement_Setting>(owners, input.settings.size());
    const auto obstacles =
        make_buffer<argus::Collision_Mesh>(owners, input.obstacles.size());
    for (usize i = 0; i < obstacles.size; ++i) {
        obstacles[i] =
            collision_view(input.obstacles[i].cast<const Collision_Mesh&>());
    }
    for (usize i = 0; i < devices.size; ++i) {
        const auto& setting =
            input.settings[i].cast<const Placement_Setting&>();
        const auto limits = get_numpy_slice<Placement_Limit>(setting.limits);
        Surface_Mount* surface = nullptr;
        if (!setting.mount.is_none()) {
            const auto& mount = setting.mount.cast<const Mount&>();
            const auto faces  = get_numpy_slice<u32>(mount.faces);
            // SurfaceMount is shared and may receive a new faces array during a
            // solve.
            owners->append(mount.faces);
            surface  = &mounts[i];
            *surface = {mount.obstacle,
                        faces,
                        mount.attachment,
                        {mount.origin_bounds[0], mount.origin_bounds[1],
                         mount.origin_bounds[2]},
                        {mount.limit_origin[0], mount.limit_origin[1],
                         mount.limit_origin[2]},
                        mount.u,
                        mount.v,
                        mount.sliding,
                        mount.align};
        }
        require(setting.subject <= static_cast<u8>(Subject::MIRROR),
                "Invalid placement subject!");
        for (const auto& limit : limits) {
            require(limit.variable <= Variable::HEIGHT,
                    "Invalid placement limit!");
        }
        devices[i] = {{static_cast<Subject>(setting.subject), setting.index,
                       collider_view(setting.collider), surface},
                      limits,
                      setting.initial_face};
    }
    return {devices, obstacles,
            input.constraint.is_none() ? nullptr : constraint,
            input.constraint.ptr(), input.check_collisions};
}

Workspace make_workspace(py::list* owners, argus::Problem* problem,
                         const Problem& config, const py::iterable& lidars,
                         nostd::Slice<Mirror> mirrors) {
    require(mirrors.size <= nostd::U16_MAX, "Too many mirrors");
    const auto input     = make_views<argus::Lidar, Lidar>(owners, lidars);
    const auto ray_count = count_rays(input);
    const auto targets   = get_numpy_slice<Target>(config.targets);
    check(argus::validate(targets, input, mirrors).error);
    auto scratch_words = config.scratch_words;
    const auto terms =
        make_terms(owners, config.terms, input.size, &scratch_words);
    *problem = {targets, terms, get_scene(config.scene), config.max_bounces};
    return {problem, input, mirrors, make_buffer<Hit>(owners, ray_count),
            make_buffer<u64>(owners, scratch_words)};
}

}

void bind_placement(py::module_& m) {
    using namespace py::literals;
    m.attr("AUTOMATIC")    = static_cast<int>(Collider_Kind::AUTOMATIC);
    m.attr("BOX")          = static_cast<int>(Collider_Kind::BOX);
    m.attr("SPHERE")       = static_cast<int>(Collider_Kind::SPHERE);
    m.attr("RECTANGLE")    = static_cast<int>(Collider_Kind::RECTANGLE);
    m.attr("MESH")         = static_cast<int>(Collider_Kind::MESH);
    m.attr("NO_VIOLATION") = static_cast<int>(Placement_Violation::NONE);
    m.attr("MOUNT_ORIGIN") =
        static_cast<int>(Placement_Violation::MOUNT_ORIGIN);
    m.attr("DEVICE_PARAMETERS") =
        static_cast<int>(Placement_Violation::DEVICE_PARAMETERS);
    m.attr("CUSTOM_RULE") = static_cast<int>(Placement_Violation::CUSTOM_RULE);
    m.attr("OBSTACLE_COLLISION") =
        static_cast<int>(Placement_Violation::OBSTACLE_COLLISION);
    m.attr("DEVICE_COLLISION") =
        static_cast<int>(Placement_Violation::DEVICE_COLLISION);

    auto problem = py::class_<Problem>(m, "Problem");
    problem
        .def(py::init([](py::capsule scene, const py::array& targets,
                         const py::iterable& terms, usize scratch_words,
                         u8 max_bounces) {
                 return Problem{std::move(scene),
                                snapshot_numpy<Target>(targets),
                                snapshot_sequence<Metric_Term>(terms),
                                scratch_words, max_bounces};
             }),
             "scene"_a, "targets"_a = nostd::Slice<const Target>{},
             "terms"_a = py::list(), "scratch_words"_a = 0, "max_bounces"_a = 0)
        .def_readwrite("scratch_words", &Problem::scratch_words)
        .def_readwrite("max_bounces", &Problem::max_bounces);
    bind_array<Target>(&problem, "targets", &Problem::targets);
    bind_sequence<Metric_Term>(&problem, "terms", &Problem::terms);
    py::class_<Collision_Mesh>(m, "CollisionMesh")
        .def(py::init<Mesh, bool>(), "mesh"_a, "solid"_a = false)
        .def_readwrite("mesh", &Collision_Mesh::mesh)
        .def_readwrite("solid", &Collision_Mesh::solid);
    py::class_<Collider>(m, "Collider")
        .def(py::init<>())
        .def_readwrite("kind", &Collider::kind)
        .def_readwrite("center", &Collider::center)
        .def_readwrite("half_extent", &Collider::half_extent)
        .def_readwrite("radius", &Collider::radius)
        .def_readwrite("geometry", &Collider::geometry);
    auto mount = py::class_<Mount>(m, "SurfaceMount");
    mount.def(py::init<>())
        .def_readwrite("obstacle", &Mount::obstacle)
        .def_readwrite("attachment", &Mount::attachment)
        .def_property(
            "origin_bounds",
            [](const Mount& mount) { return to_numpy(mount.origin_bounds, 3); },
            [](Mount& mount, const py::array& source) {
                const auto array = from_numpy<Bound>(source);
                if (!array || array.shape(0) != 3) {
                    throw py::value_error(
                        "origin_bounds requires an ndarray of length 3 with "
                        "matching dtype!");
                }
                copy_numpy(array.dtype(), mount.origin_bounds, array.data(), 3,
                           sizeof(Bound));
            })
        .def_property(
            "limit_origin",
            [](const Mount& mount) { return to_numpy(mount.limit_origin, 3); },
            [](Mount& mount, const py::array& source) {
                const auto array = from_numpy<bool>(source);
                if (!array || array.shape(0) != 3) {
                    throw py::value_error(
                        "limit_origin requires an ndarray of length 3 with "
                        "matching dtype!");
                }
                copy_numpy(array.dtype(), mount.limit_origin, array.data(), 3,
                           sizeof(bool));
            })
        .def_readwrite("u", &Mount::u)
        .def_readwrite("v", &Mount::v)
        .def_readwrite("sliding", &Mount::sliding)
        .def_readwrite("align", &Mount::align);
    bind_array<u32>(&mount, "faces", &Mount::faces);
    py::class_<Placement_Limit>(m, "PlacementLimit")
        .def(py::init([](u8 variable, Bound bound) {
                 return Placement_Limit{static_cast<Variable>(variable), bound};
             }),
             "variable"_a, "bound"_a)
        .def_property(
            "variable",
            [](const Placement_Limit& value) {
                return static_cast<u8>(value.variable);
            },
            [](Placement_Limit& value, u8 variable) {
                value.variable = static_cast<Variable>(variable);
            })
        .def_readwrite("bound", &Placement_Limit::bound);
    auto setting = py::class_<Placement_Setting>(m, "PlacementSetting");
    setting.def(py::init<>())
        .def_readwrite("subject", &Placement_Setting::subject)
        .def_readwrite("index", &Placement_Setting::index)
        .def_readwrite("collider", &Placement_Setting::collider)
        .def_property(
            "mount", [](const Placement_Setting& value) { return value.mount; },
            [](Placement_Setting& value, py::object mount) {
                if (!mount.is_none() && !py::isinstance<Mount>(mount)) {
                    throw py::type_error("Expected a SurfaceMount or None!");
                }
                value.mount = std::move(mount);
            })
        .def_readwrite("initial_face", &Placement_Setting::initial_face);
    bind_array<Placement_Limit>(&setting, "limits", &Placement_Setting::limits);
    auto setup = py::class_<Placement_Setup>(m, "PlacementSetup");
    setup.def(py::init<>())
        .def_readwrite("constraint", &Placement_Setup::constraint)
        .def_readwrite("check_collisions", &Placement_Setup::check_collisions);
    bind_sequence<Placement_Setting>(&setup, "settings",
                                     &Placement_Setup::settings);
    bind_sequence<Collision_Mesh>(&setup, "obstacles",
                                  &Placement_Setup::obstacles);
    py::class_<Placement_Anchor>(m, "PlacementAnchor")
        .def_readonly("triangle", &Placement_Anchor::triangle)
        .def_readonly("u", &Placement_Anchor::u)
        .def_readonly("v", &Placement_Anchor::v)
        .def_readonly("mounted", &Placement_Anchor::mounted);
    py::class_<Placement_Report>(m, "PlacementReport")
        .def_readonly("evaluations", &Placement_Report::evaluations)
        .def_readonly("feasible", &Placement_Report::feasible)
        .def_readonly("collision_rejections",
                      &Placement_Report::collision_rejections)
        .def_readonly("verification_scans",
                      &Placement_Report::verification_scans)
        .def_property_readonly("trace_error",
                               [](const Placement_Report& report) {
                                   return static_cast<u8>(report.trace_error);
                               })
        .def_property_readonly("violation",
                               [](const Placement_Report& report) {
                                   return static_cast<u8>(report.violation);
                               })
        .def_readonly("device", &Placement_Report::device)
        .def_readonly("other", &Placement_Report::other);

    m.def(
        "evaluate",
        [](Problem config, nostd::Slice<const float> params,
           const py::iterable& lidars, nostd::Slice<Mirror> mirrors) {
            if (params.size != get_numpy_slice<Target>(config.targets).size)
                throw py::value_error("Parameter and target counts differ!");
            py::list scratch;
            argus::Problem problem;
            auto work =
                make_workspace(&scratch, &problem, config, lidars, mirrors);
            const auto result = run([&]() -> Result<f32> {
                argus::apply(problem.targets, work.lidars, work.mirrors,
                             params);
                const auto cast =
                    argus::sim::cast(problem.scene, work.lidars, work.mirrors,
                                     problem.max_bounces, work.hits);
                if (!is_success(cast)) return {.error = cast.error};
                return {.value = argus::score(
                            problem.terms,
                            {work.lidars, work.hits, nullptr, work.scratch})};
            });
            require(nostd::isfinite(result.value),
                    "Expected a finite metric score!");
            return py::make_tuple(result.value, copy_lidars(work.lidars),
                                  mirrors, work.hits);
        },
        "problem"_a, "params"_a, "lidars"_a, "mirrors"_a,
        "Return (score, lidars, mirrors, hits) after applying the parameters "
        "and scanning.");
    m.def(
        "preview_placement",
        [](Placement_Setup setup, Problem config, const py::iterable& lidars,
           nostd::Slice<Mirror> mirrors) {
            py::list scratch;
            argus::Problem problem;
            auto work =
                make_workspace(&scratch, &problem, config, lidars, mirrors);
            const auto placement = make_placement(&scratch, setup);
            auto lidar_frames =
                make_buffer<Float3x3>(&scratch, work.lidars.size);
            auto mirror_frames = make_buffer<Float3x3>(&scratch, mirrors.size);
            Placement_Report report{};
            const auto result = run([&] {
                return argus::preview_placement(placement, &work, lidar_frames,
                                                mirror_frames, &report);
            });
            if (!result.value.feasible) {
                lidar_frames  = {};
                mirror_frames = {};
            }
            return py::make_tuple(result.value.feasible, result.value.value,
                                  copy_lidars(work.lidars), mirrors,
                                  lidar_frames, mirror_frames, report);
        },
        "setup"_a, "problem"_a, "lidars"_a, "mirrors"_a,
        "Return (feasible, score, lidars, mirrors, lidar rotations, mirror "
        "rotations, report).");
    auto hybrid   = Search_Options{};
    hybrid.method = Search_Method::HYBRID;
    m.def(
        "optimize_placement",
        [](Placement_Setup setup, Problem config, const py::iterable& lidars,
           nostd::Slice<Mirror> mirrors, Search_Options settings,
           nostd::Slice<const usize> bins, py::object dispatcher) {
            py::list scratch;
            argus::Problem problem;
            auto work =
                make_workspace(&scratch, &problem, config, lidars, mirrors);
            const auto placement = make_placement(&scratch, setup);
            auto lidar_frames =
                make_buffer<Float3x3>(&scratch, work.lidars.size);
            auto mirror_frames = make_buffer<Float3x3>(&scratch, mirrors.size);
            argus::detail::Search_Pool pool;
            defer { argus::detail::destroy(&pool); };
            const auto options = options_for(settings, bins, &dispatcher,
                                             &pool);
            const auto anchors = make_buffer<Placement_Anchor>(
                &scratch, placement.settings.size);
            Placement_Report report{};
            const auto result = run([&] {
                return argus::optimize_placement(placement, &work, lidar_frames,
                                                 mirror_frames, options,
                                                 &report, anchors);
            });
            return py::make_tuple(result.value, copy_lidars(work.lidars),
                                  mirrors, lidar_frames, mirror_frames, report,
                                  anchors);
        },
        "setup"_a, "problem"_a, "lidars"_a, "mirrors"_a, "options"_a = hybrid,
        "bins"_a = nostd::Slice<const usize>{}, "dispatch"_a = py::none(),
        "Return (score, lidars, mirrors, lidar rotations, mirror rotations, "
        "report, anchors).");
    m.def(
        "optimize_placement_params",
        [](Placement_Setup setup, Problem config, const py::iterable& lidars,
           nostd::Slice<Mirror> mirrors, nostd::Slice<float> params,
           Search_Options settings, nostd::Slice<const usize> bins,
           py::object dispatcher) {
            py::list scratch;
            argus::Problem problem;
            auto work =
                make_workspace(&scratch, &problem, config, lidars, mirrors);
            const auto placement = make_placement(&scratch, setup);
            auto lidar_frames =
                make_buffer<Float3x3>(&scratch, work.lidars.size);
            auto mirror_frames = make_buffer<Float3x3>(&scratch, mirrors.size);
            argus::detail::Search_Pool pool;
            defer { argus::detail::destroy(&pool); };
            const auto options = options_for(settings, bins, &dispatcher,
                                             &pool);
            const auto devices = make_buffer<Placement_Device>(
                &scratch, placement.settings.size);
            for (usize i = 0; i < devices.size; ++i) {
                devices[i] = placement.settings[i].device;
            }
            const Placement explicit_placement{
                devices, placement.obstacles, placement.constraint,
                placement.user, placement.check_collisions};
            const auto result = run([&] {
                return argus::optimize_placement(explicit_placement, &work,
                                                 params, lidar_frames,
                                                 mirror_frames, options);
            });
            return py::make_tuple(result.value, params,
                                  copy_lidars(work.lidars), mirrors,
                                  lidar_frames, mirror_frames);
        },
        "setup"_a, "problem"_a, "lidars"_a, "mirrors"_a, "params"_a,
        "options"_a = Search_Options{}, "bins"_a = nostd::Slice<const usize>{},
        "dispatch"_a = py::none(),
        "Return (score, parameters, lidars, mirrors, lidar rotations, mirror "
        "rotations).");
}

}

#endif
