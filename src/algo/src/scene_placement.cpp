#include <argus/scene_placement.hpp>

#include "placement_internal.hpp"

#include <argus/allocator.hpp>
#include <argus/device_config.hpp>
#include <argus/error.hpp>
#include <argus/import.hpp>
#include <argus/lidar.hpp>
#include <argus/lidar_config.hpp>
#include <argus/mirror.hpp>
#include <argus/mirror_config.hpp>
#include <argus/placement.hpp>
#include <argus/scene_config.hpp>
#include <argus/sim/instance.hpp>
#include <argus/sim/scene/scene.hpp>
#include <argus/types.hpp>
#include <argus/utils/array.hpp>
#include <argus/workspace.hpp>

#include <nostd/array.hpp>
#include <nostd/checked.hpp>
#include <nostd/math.hpp>
#include <nostd/slice.hpp>
#include <nostd/string.hpp>

namespace argus {

struct Prepared_Device {
    nostd::String id;
    nostd::Array<u32> faces;
    Pattern pattern;
    Mesh housing;
    Surface_Mount mount;
    nostd::Static_Array<Placement_Limit, static_cast<usize>(Scene_Field::COUNT)>
        limits;
    Lidar lidar;
    Mirror mirror;
};

struct Prepared_Scene {
    Mesh environment;
    Collision_Mesh obstacle;
    nostd::Array<Prepared_Device> devices;
    nostd::Array<Placement_Setting> settings;
    nostd::Array<Lidar> lidars;
    nostd::Array<Mirror> mirrors;
    nostd::Array<Float3x3> lidar_rotations;
    nostd::Array<Float3x3> mirror_rotations;
    nostd::Array<Placement_Anchor> anchors;
    nostd::Array<Hit> hits;
    nostd::Array<u64> scratch;
    Placement_Setup setup;
    Problem problem;
    Search_Options search;
    bool has_winner = false;
};

namespace {

constexpr Variable VARIABLES[] = {
    Variable::X,     Variable::Y,      Variable::Z,     Variable::YAW,
    Variable::PITCH, Variable::ROLL,   Variable::SCALE, Variable::RANGE,
    Variable::WIDTH, Variable::HEIGHT,
};
static_assert(sizeof(VARIABLES) / sizeof(*VARIABLES) ==
              static_cast<usize>(Scene_Field::COUNT));

constexpr Search_Method SEARCH_METHODS[] = {
    Search_Method::HYBRID,
    Search_Method::ADAPTIVE_HYBRID,
    Search_Method::DIFFERENTIAL_EVOLUTION,
    Search_Method::RANDOM,
};

constexpr Collider_Kind COLLIDERS[] = {
    Collider_Kind::AUTOMATIC, Collider_Kind::BOX,  Collider_Kind::SPHERE,
    Collider_Kind::RECTANGLE, Collider_Kind::MESH,
};

template <typename T>
bool allocate_buffer(nostd::Array<T>* array, usize count) noexcept {
    array->allocator = get_default_allocator();
    return try_resize(array, count);
}

Error prepare_mount(Prepared_Device* device, Placement_Setting* setting,
                    const Scene_Device& authored,
                    nostd::Slice<const Collision_Mesh> obstacles) noexcept {
    const auto& mount = authored.mount;
    if (mount.triangles.size == 0) return Error::NONE;
    const bool sliding = authored.optimize && mount.sliding;
    Surface_Mount source{.faces      = mount.triangles,
                         .attachment = mount.attachment,
                         .u          = mount.u,
                         .v          = mount.v,
                         .sliding    = sliding,
                         .align      = mount.align};
    const auto valid = validate_surface_mount(source, obstacles);
    if (!is_success(valid)) return valid.error;
    if (!allocate_buffer(&device->faces, sliding ? mount.triangles.size : 1)) {
        return fail(Error::OUT_OF_MEMORY, "Could not allocate mount faces!");
    }
    if (sliding) {
        nostd::copy(
            nostd::create_slice(device->faces.data, device->faces.size),
            nostd::create_slice(mount.triangles.data, mount.triangles.size));
        for (usize index = 0; index < device->faces.size; ++index) {
            if (device->faces[index] == mount.triangle) {
                setting->initial_face = index;
            }
        }
    } else {
        device->faces[0] = mount.triangle;
    }
    source.faces          = device->faces;
    device->mount         = source;
    setting->device.mount = &device->mount;
    return Error::NONE;
}

Error prepare_collider(Prepared_Device* device, Placement_Setting* setting,
                       const Scene_Device_Config& config,
                       bool check_collisions) noexcept {
    const auto& source =
        (config.kind == Scene_Device_Kind::LIDAR ? config.lidar.collider
                                                 : config.mirror.collider);
    auto& collider     = setting->device.collider;
    collider           = {.kind        = COLLIDERS[static_cast<usize>(source.kind)],
                          .center      = source.center,
                          .half_extent = source.half_extent,
                          .radius      = source.radius};
    const bool housing = check_collisions &&
                         source.kind == Scene_Collider_Kind::AUTOMATIC &&
                         config.kind == Scene_Device_Kind::LIDAR;
    if (!housing && source.kind != Scene_Collider_Kind::MESH) {
        return Error::NONE;
    }

    const auto& path = housing ? (config.kind == Scene_Device_Kind::LIDAR
                                      ? config.lidar.display
                                      : config.mirror.display)
                                     .path
                               : source.path;
    if (path.size == 0) {
        return fail(Error::INVALID,
                    "LiDAR collision checks require housing geometry!");
    }

    const auto imported = import_mesh(path.data);
    if (!is_success(imported)) return imported.error;
    device->housing = imported.value;
    if (device->housing.triangles.size == 0) {
        return fail(Error::INVALID,
                    "Device collider mesh contains no triangles!");
    }

    if (housing) {
        for (auto& vertex : device->housing.vertices) {
            vertex = vertex * (config.kind == Scene_Device_Kind::LIDAR
                                   ? config.lidar.display
                                   : config.mirror.display)
                                  .scale;
            if (!nostd::isfinite(vertex.x) || !nostd::isfinite(vertex.y) ||
                !nostd::isfinite(vertex.z)) {
                return fail(Error::INVALID,
                            "Invalid scaled LiDAR housing vertex!");
            }
        }
    }
    collider.geometry = {.mesh  = create_view(device->housing),
                         .solid = source.solid};
    return Error::NONE;
}

Error prepare_devices(Prepared_Scene* scene, const Scene_Config& config,
                      usize scratch_words) noexcept {
    if (config.devices.size > nostd::U32_MAX) {
        return fail(Error::INVALID, "Too many scene devices!");
    }

    const auto directory_size = config.devices.size;
    if (!allocate_buffer(&scene->devices, directory_size) ||
        !allocate_buffer(&scene->settings, directory_size) ||
        !allocate_buffer(&scene->anchors, directory_size)) {
        return fail(Error::OUT_OF_MEMORY, "Could not allocate scene devices!");
    }

    u32 lidar_count  = 0;
    u32 mirror_count = 0;
    usize rays       = 0;
    for (usize index = 0; index < directory_size; ++index) {
        auto& device         = scene->devices[index];
        auto& setting        = scene->settings[index];
        const auto& authored = config.devices[index];
        const bool lidar     = authored.config.kind == Scene_Device_Kind::LIDAR;
        device.id.allocator  = get_default_allocator();
        if (!nostd::try_reserve(&device.id, authored.id.size)) {
            return fail(Error::OUT_OF_MEMORY,
                        "Could not copy scene device ID!");
        }

        nostd::append(&device.id, nostd::to_string_view(authored.id));
        setting.device.subject = lidar ? Subject::LIDAR : Subject::MIRROR;
        setting.device.index   = lidar ? lidar_count++ : mirror_count++;
        auto error =
            prepare_mount(&device, &setting, authored, scene->setup.obstacles);
        if (error == Error::NONE) {
            error = prepare_collider(&device, &setting, authored.config,
                                     config.check_collisions);
        }
        if (error != Error::NONE) return error;
        if (authored.optimize) {
            for (usize field = 0;
                 field < static_cast<usize>(Scene_Field::COUNT); ++field) {
                const auto limit = authored.bounds[field];
                if (limit.set) {
                    nostd::append(&device.limits,
                                  {.variable = VARIABLES[field],
                                   .bound    = {limit.min, limit.max}});
                }
            }
        }

        setting.limits =
            nostd::create_slice(device.limits.data, device.limits.size);
        if (lidar) {
            const auto pattern =
                create_ray_pattern(authored.config.lidar.pattern);
            if (!is_success(pattern)) return pattern.error;
            device.pattern = pattern.value;
            device.lidar   = {.pattern     = create_view(device.pattern),
                              .position    = authored.position,
                              .orientation = authored.orientation,
                              .scale    = authored.config.lidar.scan_angle_scale,
                              .distance = authored.config.lidar.range};
            if (!nostd::try_add(&rays, rays, device.pattern.directions.size)) {
                return fail(Error::INVALID, "Too many scene scan rays!");
            }
        } else {
            device.mirror = {.position    = authored.position,
                             .orientation = authored.orientation,
                             .extent      = authored.config.mirror.mirror_size};
        }
    }

    if (mirror_count > nostd::U16_MAX) {
        return fail(Error::INVALID, "Too many scene mirrors!");
    }
    if (!allocate_buffer(&scene->lidars, lidar_count) ||
        !allocate_buffer(&scene->mirrors, mirror_count) ||
        !allocate_buffer(&scene->lidar_rotations, lidar_count) ||
        !allocate_buffer(&scene->mirror_rotations, mirror_count) ||
        !allocate_buffer(&scene->hits, rays) ||
        !allocate_buffer(&scene->scratch, scratch_words)) {
        return fail(Error::OUT_OF_MEMORY,
                    "Could not allocate scene scan buffers!");
    }
    scene->setup.settings = scene->settings;
    return Error::NONE;
}

void apply_limits(Scene_Device* device, const Placement_Setting& setting,
                  const Lidar& lidar, const Mirror& mirror) noexcept {
    const bool sensor   = setting.device.subject == Subject::LIDAR;
    const auto position = sensor ? lidar.position : mirror.position;
    const auto angles   = sensor ? lidar.orientation : mirror.orientation;
    for (const auto& limit : setting.limits) {
        switch (limit.variable) {
            using enum Variable;
            case X:
                if (setting.device.mount == nullptr) {
                    device->position.x = position.x;
                }
                break;
            case Y:
                if (setting.device.mount == nullptr) {
                    device->position.y = position.y;
                }
                break;
            case Z:
                if (setting.device.mount == nullptr) {
                    device->position.z = position.z;
                }
                break;
            case YAW:
                device->orientation.yaw = angles.yaw;
                break;
            case PITCH:
                device->orientation.pitch = angles.pitch;
                break;
            case ROLL:
                device->orientation.roll = angles.roll;
                break;
            case SCALE:
                device->config.lidar.scan_angle_scale = lidar.scale;
                break;
            case RANGE:
                device->config.lidar.range = lidar.distance;
                break;
            case WIDTH:
                device->config.mirror.mirror_size.width = mirror.extent.width;
                break;
            case HEIGHT:
                device->config.mirror.mirror_size.height = mirror.extent.height;
                break;
        }
    }
}

usize find_device(const Prepared_Scene& scene, nostd::String_View id) noexcept {
    for (usize index = 0; index < scene.devices.size; ++index) {
        if (nostd::to_string_view(scene.devices[index].id) == id) return index;
    }
    return scene.devices.size;
}

Error apply_device(Scene_Device* device, const Prepared_Scene& scene) noexcept {
    const auto index = find_device(scene, device->id);
    if (index == scene.devices.size) {
        return fail(Error::INVALID, "Winner is missing scene device %!",
                    device->id);
    }

    const auto& setting = scene.settings[index];
    const bool lidar    = setting.device.subject == Subject::LIDAR;
    if (lidar != (device->config.kind == Scene_Device_Kind::LIDAR) ||
        (setting.device.mount != nullptr) !=
            (device->mount.triangles.size != 0)) {
        return fail(Error::INVALID, "Winner device kind or mount changed!");
    }

    const auto slot = setting.device.index;
    apply_limits(device, setting, lidar ? scene.lidars[slot] : Lidar{},
                 lidar ? Mirror{} : scene.mirrors[slot]);
    if (setting.device.mount != nullptr && setting.device.mount->sliding) {
        if (!device->optimize || !device->mount.sliding) {
            return fail(Error::INVALID, "Winner destination mount is locked!");
        }
        const auto anchor      = scene.anchors[index];
        device->mount.triangle = anchor.triangle;
        device->mount.u        = anchor.u;
        device->mount.v        = anchor.v;
    }
    return Error::NONE;
}

}

auto prepare_scene(const Scene_Config& config, sim::Instance instance,
                   const Scene_Prepare_Options& options) noexcept
    -> Result<Prepared_Scene*> {
    if (!sim::is_valid(instance)) {
        return {.error = fail(Error::INVALID,
                              "Scene requires a live simulation instance!")};
    }
    const auto valid = validate_scene_config(config);
    if (!is_success(valid)) return {.error = valid.error};

    for (const auto& term : options.terms) {
        if (term.metric == nullptr || !nostd::isfinite(term.weight))
            return {.error =
                        fail(Error::INVALID, "Invalid scene scoring term!")};
    }
    const auto allocator = get_default_allocator();
    auto* prepared       = nostd::allocate_array<Prepared_Scene>(allocator, 1);
    if (prepared == nullptr) {
        return {.error = fail(Error::OUT_OF_MEMORY,
                              "Could not allocate prepared scene!")};
    }
    *prepared       = {};
    const auto mesh = import_mesh(config.environment.data);
    auto error      = mesh.error;
    if (error == Error::NONE) {
        prepared->environment = mesh.value;
        if (mesh.value.triangles.size == 0) {
            error =
                fail(Error::INVALID, "Environment mesh contains no triangles!");
        }
    }
    if (error == Error::NONE) {
        prepared->obstacle = {.mesh  = create_view(prepared->environment),
                              .solid = config.environment_solid};
        prepared->setup    = {
            .obstacles        = nostd::create_slice(&prepared->obstacle, 1),
            .constraint       = options.constraint,
            .user             = options.constraint_user,
            .check_collisions = config.check_collisions};
        error = prepare_devices(prepared, config, options.scratch_words);
    }
    if (error == Error::NONE) {
        const auto scene = sim::create_scene(instance, prepared->obstacle.mesh);
        error            = scene.error;
        prepared->problem  = {.terms       = options.terms,
                              .scene       = scene.value,
                              .max_bounces = options.max_bounces};
        const auto& search = config.search;
        prepared->search   = {
            .seed          = search.seed,
            .evaluations   = search.evaluations,
            .population    = search.population,
            .mutation      = search.mutation,
            .crossover     = search.crossover,
            .method        = SEARCH_METHODS[static_cast<usize>(search.method)],
            .dispatch      = options.dispatch,
            .dispatch_user = options.dispatch_user,
            .concurrency   = search.batch_size,
            .worker_count  = search.worker_count};
    }
    if (error != Error::NONE) {
        destroy(prepared);
        return {.error = error};
    }
    return {.value = prepared};
}

auto optimize_scene(Prepared_Scene* scene, Placement_Report* report) noexcept
    -> Result<f32> {
    if (scene == nullptr) {
        return {.error = fail(Error::INVALID, "Missing prepared scene!")};
    }

    scene->has_winner = false;
    for (usize index = 0; index < scene->devices.size; ++index) {
        const auto& device = scene->devices[index];
        const auto& state  = scene->settings[index].device;
        if (state.subject == Subject::LIDAR) {
            scene->lidars[state.index] = device.lidar;
        } else {
            scene->mirrors[state.index] = device.mirror;
        }
    }
    Workspace work{.problem = &scene->problem,
                   .lidars  = scene->lidars,
                   .mirrors = scene->mirrors,
                   .hits    = scene->hits,
                   .scratch = scene->scratch};
    const auto result = optimize_placement(
        scene->setup, &work, scene->lidar_rotations, scene->mirror_rotations,
        scene->search, report, scene->anchors);
    scene->has_winner = is_success(result);
    return result;
}

auto apply_scene_winner(Scene_Config* config,
                        const Prepared_Scene& scene) noexcept -> Result<void> {
    if (config == nullptr || !scene.has_winner ||
        config->devices.size != scene.devices.size) {
        return {.error =
                    fail(Error::INVALID, "No matching verified scene winner!")};
    }
    const auto valid = validate_scene_config(*config);
    if (!is_success(valid)) return valid;

    nostd::Array<Scene_Device> devices;
    if (!allocate_buffer(&devices, config->devices.size)) {
        return {.error = fail(Error::OUT_OF_MEMORY,
                              "Could not stage scene winner!")};
    }

    auto error = Error::NONE;
    for (usize index = 0; index < devices.size && error == Error::NONE;
         ++index) {
        devices[index] = config->devices[index];
        error          = apply_device(&devices[index], scene);
    }
    if (error == Error::NONE) {
        auto staged    = *config;
        staged.devices = devices;
        error          = validate_scene_config(staged).error;
    }
    if (error == Error::NONE) {
        nostd::copy(
            nostd::create_slice(config->devices.data, config->devices.size),
            nostd::create_slice(devices.data, devices.size));
    }
    nostd::destroy(&devices);
    return {.error = error};
}

void destroy(Prepared_Scene* scene) noexcept {
    if (scene == nullptr) return;
    sim::destroy(scene->problem.scene);
    for (auto& device : scene->devices) {
        nostd::destroy(&device.id);
        nostd::destroy(&device.faces);
        destroy(&device.pattern);
        destroy(&device.housing);
    }
    destroy(&scene->environment);
    nostd::destroy(&scene->devices);
    nostd::destroy(&scene->settings);
    nostd::destroy(&scene->lidars);
    nostd::destroy(&scene->mirrors);
    nostd::destroy(&scene->lidar_rotations);
    nostd::destroy(&scene->mirror_rotations);
    nostd::destroy(&scene->anchors);
    nostd::destroy(&scene->hits);
    nostd::destroy(&scene->scratch);
    nostd::free(get_default_allocator(), scene);
}

Mesh_View get_scene_geometry(const Prepared_Scene& scene) noexcept {
    return create_view(scene.environment);
}

Placement_Poses get_scene_winner(const Prepared_Scene& scene) noexcept {
    if (!scene.has_winner) return {};
    return {.lidars           = scene.lidars,
            .mirrors          = scene.mirrors,
            .lidar_rotations  = scene.lidar_rotations,
            .mirror_rotations = scene.mirror_rotations};
}

}
