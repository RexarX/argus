#include <argus/scene_config.hpp>

#include <argus/device_config.hpp>
#include <argus/error.hpp>
#include <argus/lidar.hpp>
#include <argus/lidar_config.hpp>
#include <argus/math.hpp>
#include <argus/mirror_config.hpp>
#include <argus/utils/array.hpp>

#include "json_reflect.hpp"
#include "resource_files.hpp"

#include <nostd/array.hpp>
#include <nostd/defer.hpp>
#include <nostd/filesystem.hpp>
#include <nostd/math.hpp>
#include <nostd/mem/allocator.hpp>
#include <nostd/mem/temporary_storage.hpp>
#include <nostd/slice.hpp>
#include <nostd/string.hpp>
#include <nostd/string_view.hpp>

#include <yyjson.h>

#include <cstdlib>

namespace argus {

namespace json_reflect {

constexpr u32 FORMAT_VERSION        = 1;
constexpr const char* FIELD_NAMES[] = {
    "x",     "y",     "z",      "yaw", "pitch", "roll", "scan_angle_scale",
    "range", "width", "height",
};
static_assert(sizeof(FIELD_NAMES) / sizeof(*FIELD_NAMES) ==
              static_cast<usize>(Scene_Field::COUNT));

yyjson_mut_val* transfer(Codec* codec, yyjson_val* node,
                         Scene_Search* value) noexcept {
    return record(codec, node, [codec, value](Object* object) {
        member(
            codec, object, "method",
            [codec, value](yyjson_val* item) {
                constexpr nostd::String_View names[] = {
                    "hybrid", "adaptive_hybrid", "differential_evolution",
                    "random"};
                return enumeration(
                    codec, item, &value->method,
                    nostd::create_slice(names, sizeof(names) / sizeof(*names)));
            },
            false);
        field(codec, object, "seed", &value->seed, false);
        field(codec, object, "evaluations", &value->evaluations, false);
        field(codec, object, "population", &value->population, false);
        field(codec, object, "mutation", &value->mutation, false);
        field(codec, object, "crossover", &value->crossover, false);
        field(codec, object, "batch_size", &value->batch_size, false);
        if (field(codec, object, "worker_count", &value->worker_count, false,
                  value->worker_count != 0) &&
            value->worker_count == 0) {
            invalid(codec, "worker_count must be positive!");
        }
    });
}

yyjson_mut_val* transfer(Codec* codec, yyjson_val* node,
                         Scene_Coverage* value) noexcept {
    return record(codec, node, [codec, value](Object* object) {
        field(codec, object, "voxel", &value->voxel);
        const bool has_dims =
            value->dims.x != 0 || value->dims.y != 0 || value->dims.z != 0;
        field(codec, object, "dims", &value->dims, false, has_dims);
    });
}

yyjson_mut_val* transfer(Codec* codec, yyjson_val* node,
                         Scene_Pattern* value) noexcept {
    return record(codec, node, [codec, value](Object* object) {
        asset_field(codec, object, "path", &value->path, false);
        if (value->path.size != 0) return;
        field(codec, object, "horizontal_fov", &value->horizontal_fov);
        field(codec, object, "vertical_fov", &value->vertical_fov);
        field(codec, object, "columns", &value->columns);
        field(codec, object, "rows", &value->rows);
    });
}

yyjson_mut_val* transfer(Codec* codec, yyjson_val* node,
                         Scene_Display* value) noexcept {
    return record(codec, node, [codec, value](Object* object) {
        asset_field(codec, object, "path", &value->path);
        field(codec, object, "scale", &value->scale, false);
    });
}

yyjson_mut_val* transfer(Codec* codec, yyjson_val* node,
                         Scene_Collider* value) noexcept {
    return record(codec, node, [codec, value](Object* object) {
        member(codec, object, "kind", [codec, value](yyjson_val* item) {
            constexpr nostd::String_View names[] = {
                "automatic", "box", "sphere", "rectangle", "mesh"};
            return enumeration(
                codec, item, &value->kind,
                nostd::create_slice(names, sizeof(names) / sizeof(*names)));
        });
        switch (value->kind) {
            using enum Scene_Collider_Kind;
            case AUTOMATIC:
                break;
            case MESH:
                asset_field(codec, object, "path", &value->path);
                field(codec, object, "solid", &value->solid, false);
                break;
            case SPHERE:
                field(codec, object, "center", &value->center, false);
                field(codec, object, "radius", &value->radius);
                break;
            case BOX:
            case RECTANGLE:
                field(codec, object, "center", &value->center, false);
                field(codec, object, "half_extent", &value->half_extent);
                break;
        }
    });
}

yyjson_mut_val* transfer(Codec* codec, yyjson_val* node,
                         Scene_Device_Config* value) noexcept {
    return record(codec, node, [codec, value](Object* object) {
        member(codec, object, "kind", [codec, value](yyjson_val* item) {
            constexpr nostd::String_View names[] = {"lidar", "mirror"};
            return enumeration(
                codec, item, &value->kind,
                nostd::create_slice(names, sizeof(names) / sizeof(*names)));
        });
        if (value->kind == Scene_Device_Kind::LIDAR) {
            reflect_lidar(codec, object, &value->lidar);
        } else {
            reflect_mirror(codec, object, &value->mirror);
        }
        auto* display  = value->kind == Scene_Device_Kind::LIDAR
                             ? &value->lidar.display
                             : &value->mirror.display;
        auto* collider = value->kind == Scene_Device_Kind::LIDAR
                             ? &value->lidar.collider
                             : &value->mirror.collider;
        field(codec, object, "display", display, false,
              display->path.size != 0);
        field(codec, object, "collider", collider, false,
              collider->kind != Scene_Collider_Kind::AUTOMATIC);
    });
}

yyjson_mut_val* transfer(Codec* codec, yyjson_val* node,
                         Scene_Mount* value) noexcept {
    return record(codec, node, [codec, value](Object* object) {
        field(codec, object, "triangles", &value->triangles);
        field(codec, object, "triangle", &value->triangle);
        f32 anchor[] = {value->u, value->v};
        member(codec, object, "anchor", [codec, &anchor](yyjson_val* item) {
            return sequence(codec, item, nostd::create_slice(anchor, 2));
        });
        value->u = anchor[0];
        value->v = anchor[1];
        field(codec, object, "attachment", &value->attachment, false);
        field(codec, object, "sliding", &value->sliding, false);
        field(codec, object, "align", &value->align, false);
        if (value->triangles.size == 0) {
            invalid(codec, "A mount needs triangles!");
        }
    });
}

yyjson_mut_val* transfer(Codec* codec, yyjson_val* node,
                         Scene_Device* value) noexcept {
    return record(codec, node, [codec, value](Object* object) {
        field(codec, object, "id", &value->id);
        field(codec, object, "config", &value->config);
        field(codec, object, "position", &value->position);
        field(codec, object, "orientation", &value->orientation);
        field(codec, object, "optimize", &value->optimize);
        field(codec, object, "mount", &value->mount, false,
              value->mount.triangles.size != 0);
        member(
            codec, object, "bounds",
            [codec, value](yyjson_val* item) {
                return record(codec, item, [codec, value](Object* limits) {
                    for (usize index = 0;
                         index < static_cast<usize>(Scene_Field::COUNT);
                         ++index) {
                        auto& limit     = value->bounds[index];
                        f32 endpoints[] = {limit.min, limit.max};
                        if (member(
                                codec, limits, FIELD_NAMES[index],
                                [codec, &endpoints](yyjson_val* entry) {
                                    return sequence(
                                        codec, entry,
                                        nostd::create_slice(endpoints, 2));
                                },
                                false, limit.set) &&
                            codec->output == nullptr) {
                            limit = {.min = endpoints[0],
                                     .max = endpoints[1],
                                     .set = true};
                        }
                    }
                });
            },
            false);
    });
}

namespace {

void version(Codec* codec, Object* object) noexcept {
    u64 revision = FORMAT_VERSION;
    field(codec, object, "version", &revision);
    if (codec->error == Error::NONE && revision != FORMAT_VERSION) {
        codec->error =
            fail(Error::UNSUPPORTED, "Unsupported scene JSON version!");
    }
}

}

yyjson_mut_val* transfer(Codec* codec, yyjson_val* node,
                         Scene_Config* value) noexcept {
    return record(codec, node, [codec, value](Object* object) {
        version(codec, object);
        asset_field(codec, object, "environment", &value->environment);
        field(codec, object, "check_collisions", &value->check_collisions,
              false);
        field(codec, object, "environment_solid", &value->environment_solid,
              false);
        field(codec, object, "coverage", &value->coverage, false);
        field(codec, object, "optimizer", &value->search, false);
        field(codec, object, "devices", &value->devices);
    });
}

}

namespace {

void destroy_device(Scene_Device* device) noexcept {
    destroy(&device->config.lidar);
    destroy(&device->config.mirror);
    nostd::destroy(&device->mount.triangles);
    nostd::destroy(&device->id);
}

bool finite(Float3 value) noexcept {
    return nostd::isfinite(value.x) && nostd::isfinite(value.y) &&
           nostd::isfinite(value.z);
}

bool positive(f32 value) noexcept {
    return nostd::isfinite(value) && value > 0;
}

bool valid_asset(nostd::String_View path) noexcept {
    return resource_files::valid_string(path) &&
           nostd::is_absolute_path(path) && !nostd::is_directory(path) &&
           nostd::path_exists(path);
}

bool valid_grid(const Scene_Pattern& pattern) noexcept {
    return nostd::isfinite(pattern.horizontal_fov) &&
           pattern.horizontal_fov >= 0 &&
           pattern.horizontal_fov <= 2 * nostd::F32_PI &&
           nostd::isfinite(pattern.vertical_fov) && pattern.vertical_fov >= 0 &&
           pattern.vertical_fov <= nostd::F32_PI && pattern.columns > 0 &&
           pattern.rows > 0 &&
           (pattern.vertical_fov > 0 || pattern.rows == 1) &&
           static_cast<usize>(pattern.columns) <=
               nostd::USIZE_MAX / pattern.rows;
}

bool valid_optics(const Scene_Device_Config& config) noexcept {
    const auto& pattern = config.lidar.pattern;
    switch (config.kind) {
        using enum Scene_Device_Kind;
        case LIDAR:
            return positive(config.lidar.range) &&
                   positive(config.lidar.scan_angle_scale) &&
                   (pattern.path.size != 0 ? valid_asset(pattern.path)
                                           : valid_grid(pattern));
        case MIRROR:
            return positive(config.mirror.mirror_size.width) &&
                   positive(config.mirror.mirror_size.height);
    }
    return false;
}

bool valid_collider(const Scene_Collider& collider) noexcept {
    switch (collider.kind) {
        using enum Scene_Collider_Kind;
        case AUTOMATIC:
            return true;
        case MESH:
            return valid_asset(collider.path);
        case SPHERE:
            return finite(collider.center) && positive(collider.radius);
        case BOX:
        case RECTANGLE:
            return finite(collider.center) &&
                   positive(collider.half_extent.x) &&
                   positive(collider.half_extent.y) &&
                   (collider.kind == BOX
                        ? positive(collider.half_extent.z)
                        : nostd::isfinite(collider.half_extent.z));
    }
    return false;
}

bool valid_config(const Scene_Device_Config& config) noexcept {
    const auto& collider = config.kind == Scene_Device_Kind::LIDAR
                               ? config.lidar.collider
                               : config.mirror.collider;
    const auto& display  = config.kind == Scene_Device_Kind::LIDAR
                               ? config.lidar.display
                               : config.mirror.display;
    return valid_optics(config) && valid_collider(collider) &&
           (display.path.size == 0 ||
            (valid_asset(display.path) && positive(display.scale)));
}

bool valid_mount(const Scene_Mount& mount) noexcept {
    if (mount.triangles.size == 0) return true;
    if (!finite(mount.attachment) || !nostd::isfinite(mount.u) ||
        !nostd::isfinite(mount.v) || mount.u < 0 || mount.v < 0 ||
        mount.u + mount.v > 1) {
        return false;
    }
    bool selected = false;
    for (usize index = 0; index < mount.triangles.size; ++index) {
        const auto triangle = mount.triangles[index];
        selected |= triangle == mount.triangle;
        for (usize prior = 0; prior < index; ++prior) {
            if (mount.triangles[prior] == triangle) return false;
        }
    }
    return selected;
}

bool valid_limits(const Scene_Device& device) noexcept {
    const auto& config = device.config;
    const auto& angle  = device.orientation;
    const f32 values[] = {device.position.x,
                          device.position.y,
                          device.position.z,
                          angle.yaw,
                          angle.pitch,
                          angle.roll,
                          config.lidar.scan_angle_scale,
                          config.lidar.range,
                          config.mirror.mirror_size.width,
                          config.mirror.mirror_size.height};
    const bool lidar   = config.kind == Scene_Device_Kind::LIDAR;
    for (usize index = 0; index < static_cast<usize>(Scene_Field::COUNT);
         ++index) {
        const auto limit = device.bounds[index];
        if (!limit.set) continue;
        const auto field = static_cast<Scene_Field>(index);
        const bool optic = field >= Scene_Field::SCAN_ANGLE_SCALE;
        if (!nostd::isfinite(limit.min) || !nostd::isfinite(limit.max) ||
            limit.min > limit.max ||
            (optic &&
             (limit.min <= 0 || lidar != (field <= Scene_Field::RANGE))) ||
            (field == Scene_Field::PITCH && (limit.min <= -nostd::F32_PI / 2 ||
                                             limit.max >= nostd::F32_PI / 2))) {
            return false;
        }
        const bool mount_origin =
            device.mount.triangles.size != 0 && field <= Scene_Field::Z;
        if (device.optimize && !mount_origin && limit.min != limit.max &&
            (values[index] < limit.min || values[index] > limit.max)) {
            return false;
        }
    }
    return true;
}

bool valid_search(const Scene_Search& search) noexcept {
    return search.method <= Scene_Search_Method::RANDOM &&
           search.evaluations > 0 && search.population >= 4 &&
           positive(search.mutation) && search.mutation <= 2 &&
           nostd::isfinite(search.crossover) && search.crossover >= 0 &&
           search.crossover <= 1 && search.batch_size > 0;
}

bool valid_coverage(const Scene_Coverage& coverage) noexcept {
    if (!positive(coverage.voxel)) return false;

    const auto dims = coverage.dims;
    if (dims.x == 0 && dims.y == 0 && dims.z == 0) return true;
    if (dims.x == 0 || dims.y == 0 || dims.z == 0) return false;

    const u64 xy = static_cast<u64>(dims.x) * dims.y;
    return xy <= static_cast<u64>(nostd::U32_MAX) / dims.z;
}

bool contains_id(const Scene_Config& scene, nostd::String_View id) noexcept {
    for (const auto& device : scene.devices) {
        if (nostd::to_string_view(device.id) == id) return true;
    }
    return false;
}

}

using namespace json_reflect;

Scene_Config create_scene_config(nostd::Allocator allocator) noexcept {
    return {.devices = {.allocator = allocator}, .allocator = allocator};
}

auto load_scene_config(nostd::String_View path,
                       nostd::Allocator allocator) noexcept
    -> Result<Scene_Config> {
    if (!nostd::is_valid(allocator)) {
        return {.error = fail(Error::INVALID, "Invalid scene allocator!")};
    }

    nostd::String filename;
    auto error = resource_files::absolute_path(
        path, nostd::get_temporary_allocator(), &filename);
    auto scene = create_scene_config(allocator);
    if (error == Error::NONE) {
        const auto document = read_document(filename);
        error               = document.error;
        if (is_success(document)) {
            Codec codec{.allocator = allocator,
                        .directory = nostd::get_parent(filename)};
            transfer(&codec, yyjson_doc_get_root(document.value), &scene);
            yyjson_doc_free(document.value);
            error = codec.error;
            if (error == Error::NONE)
                error = validate_scene_config(scene).error;
        }
    }
    nostd::destroy(&filename);
    if (error != Error::NONE) destroy(&scene);
    return {.value = scene, .error = error};
}

template <typename F>
auto save_config(nostd::String_View path, F root) noexcept -> Result<void> {
    const auto allocator = nostd::get_temporary_allocator();
    nostd::String filename;
    defer {
        nostd::destroy(&filename);
    };
    auto error = resource_files::absolute_path(
        path, nostd::get_temporary_allocator(), &filename);
    if (error == Error::NONE) {
        auto* document = yyjson_mut_doc_new(nullptr);
        if (document == nullptr) {
            error =
                fail(Error::OUT_OF_MEMORY, "Could not allocate scene JSON!");
        } else {
            Codec codec = {.allocator = allocator,
                           .directory = nostd::get_parent(filename),
                           .output    = document};
            yyjson_mut_doc_set_root(document, root(&codec));
            error = codec.error;
            if (error == Error::NONE) {
                usize size = 0;
                yyjson_write_err write_error{};
                auto* contents = yyjson_mut_write_opts(
                    document, YYJSON_WRITE_PRETTY | YYJSON_WRITE_NEWLINE_AT_END,
                    nullptr, &size, &write_error);
                if (contents != nullptr) {
                    defer {
                        std::free(contents);
                    };
                    error = resource_files::replace(
                        filename, nostd::create_string_view(contents, size));
                } else {
                    error = fail(
                        write_error.code == YYJSON_WRITE_ERROR_MEMORY_ALLOCATION
                            ? Error::OUT_OF_MEMORY
                            : Error::INVALID,
                        "Could not serialize scene JSON!");
                }
            }
            yyjson_mut_doc_free(document);
        }
    }
    return {.error = error};
}

auto save_scene_config(const Scene_Config& scene,
                       nostd::String_View path) noexcept -> Result<void> {
    const auto validation = validate_scene_config(scene);
    if (!is_success(validation)) return validation;
    return save_config(path, [&scene](Codec* codec) {
        auto view = scene;
        return transfer(codec, nullptr, &view);
    });
}

auto save_device_config(const Scene_Device_Config& config,
                        nostd::String_View path) noexcept -> Result<void> {
    if (!valid_config(config))
        return {.error = fail(Error::INVALID, "Invalid device config!")};
    return save_config(path, [&config](Codec* codec) {
        auto view = config;
        return record(codec, nullptr, [codec, &view](Object* object) {
            version(codec, object);
            field(codec, object, "config", &view);
        });
    });
}

auto import_device_preset(Scene_Config* scene, nostd::String_View path,
                          nostd::String_View id) noexcept -> Result<void> {
    if (scene == nullptr || !nostd::is_valid(scene->allocator) ||
        !resource_files::valid_string(id) || contains_id(*scene, id)) {
        return {.error = fail(Error::INVALID,
                              "Invalid scene or duplicate device ID!")};
    }

    nostd::String filename;
    auto error = resource_files::absolute_path(
        path, nostd::get_temporary_allocator(), &filename);
    Scene_Device device;
    if (error == Error::NONE) {
        const auto document = read_document(filename);
        error               = document.error;
        if (is_success(document)) {
            Codec codec{.allocator = scene->allocator,
                        .directory = nostd::get_parent(filename)};
            record(&codec, yyjson_doc_get_root(document.value),
                   [&codec, &device](Object* object) {
                       version(&codec, object);
                       field(&codec, object, "config", &device.config);
                   });
            yyjson_doc_free(document.value);
            error = codec.error;
        }
    }

    nostd::destroy(&filename);
    if (error == Error::NONE && !valid_config(device.config)) {
        error = fail(Error::INVALID, "Invalid preset config or missing asset!");
    }
    if (error == Error::NONE) {
        error = resource_files::copy(id, scene->allocator, &device.id);
    }
    if (error == Error::NONE && !try_append(&scene->devices, device)) {
        error = fail(Error::OUT_OF_MEMORY, "Could not append preset device!");
    }
    if (error != Error::NONE) destroy_device(&device);
    return {.error = error};
}

Result<Pattern> load_ray_pattern(nostd::String_View path,
                                 nostd::Allocator allocator) noexcept {
    if (!nostd::is_valid(allocator) || !resource_files::valid_string(path)) {
        return {.error = fail(Error::INVALID, "Invalid ray pattern input!")};
    }
    const auto document = read_document(path);
    if (!is_success(document)) return {.error = document.error};

    Codec codec{.allocator = allocator};
    auto pattern = create_pattern_with(allocator);
    record(&codec, yyjson_doc_get_root(document.value), [&](Object* object) {
        version(&codec, object);
        field(&codec, object, "directions", &pattern.directions);
    });
    yyjson_doc_free(document.value);
    if (pattern.directions.size == 0) invalid(&codec, "Ray pattern is empty!");
    for (const auto direction : pattern.directions) {
        if (nostd::abs(get_length_squared(direction) - 1.0f) > 1.0e-4f) {
            invalid(&codec, "Ray pattern directions must be unit vectors!");
        }
    }

    if (codec.error != Error::NONE) destroy(&pattern);
    return {.value = pattern, .error = codec.error};
}

auto create_ray_pattern(const Scene_Pattern& source,
                        nostd::Allocator allocator) noexcept
    -> Result<Pattern> {
    if (source.path.size != 0) return load_ray_pattern(source.path, allocator);
    if (!nostd::is_valid(allocator) || !valid_grid(source)) {
        return {.error = fail(Error::INVALID, "Invalid uniform scan pattern!")};
    }

    auto pattern     = create_pattern_with(allocator);
    const auto count = static_cast<usize>(source.columns) * source.rows;
    if (!try_resize(&pattern.directions, count)) {
        return {.error = fail(Error::OUT_OF_MEMORY,
                              "Could not allocate uniform scan pattern!")};
    }

    fill_uniform_pattern(source.horizontal_fov, source.vertical_fov,
                         source.columns, source.rows, &pattern);
    return {.value = pattern};
}

void destroy(Scene_Config* scene) noexcept {
    if (scene == nullptr) return;
    for (auto& device : scene->devices) {
        destroy_device(&device);
    }
    nostd::destroy(&scene->devices);
    nostd::destroy(&scene->environment);
    *scene = {};
}

Result<void> validate_scene_config(const Scene_Config& scene) noexcept {
    if (!valid_asset(scene.environment) || !valid_search(scene.search) ||
        !valid_coverage(scene.coverage)) {
        return {.error = fail(Error::INVALID,
                              "Invalid optimizer, coverage grid, or missing "
                              "environment asset!")};
    }

    for (usize index = 0; index < scene.devices.size; ++index) {
        const auto& device = scene.devices[index];
        const auto& angle  = device.orientation;
        if (!resource_files::valid_string(device.id) ||
            !valid_config(device.config) || !finite(device.position) ||
            !nostd::isfinite(angle.yaw) || !nostd::isfinite(angle.roll) ||
            !(nostd::abs(angle.pitch) < nostd::F32_PI / 2) ||
            !valid_mount(device.mount) || !valid_limits(device)) {
            return {.error = fail(
                        Error::INVALID,
                        "Invalid device settings or missing asset at index %!",
                        index)};
        }
        for (usize prior = 0; prior < index; ++prior) {
            if (scene.devices[prior].id == device.id) {
                return {.error =
                            fail(Error::INVALID, "Duplicate scene device ID!")};
            }
        }
    }
    return {};
}

namespace json_reflect {
auto load_device_config(nostd::String_View path, nostd::Allocator allocator,
                        Scene_Device_Kind kind) noexcept
    -> Result<Scene_Device_Config> {
    auto scene  = create_scene_config(allocator);
    auto result = import_device_preset(&scene, path, "preset");
    Scene_Device_Config config;
    if (is_success(result)) {
        if (scene.devices[0].config.kind != kind) {
            result.error = fail(Error::INVALID, "Wrong preset device kind!");
        } else {
            config                  = scene.devices[0].config;
            scene.devices[0].config = {};
        }
    }

    destroy(&scene);
    return {.value = config, .error = result.error};
}
}

}
