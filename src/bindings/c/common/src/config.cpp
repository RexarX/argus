#include <argus/lidar_config.h>
#include <argus/mirror_config.h>
#include <argus/scene_config.h>

#include <binding.hpp>
#include "scene_config_binding.hpp"

#include <argus/types.h>
#include <argus/allocator.hpp>
#include <argus/error.hpp>
#include <argus/lidar.hpp>
#include <argus/lidar_config.hpp>
#include <argus/mirror_config.hpp>
#include <argus/scene_config.hpp>

#include <nostd/array.hpp>
#include <nostd/types.hpp>
#include <nostd/string_view.hpp>

#include <stddef.h>

using namespace argus;
using namespace argus::binding;

struct Argus_Lidar_Config {
    Lidar_Config value;
};

struct Argus_Mirror_Config {
    Mirror_Config value;
};

struct Argus_Ray_Pattern {
    Pattern value;
};

namespace {

template <typename Record, typename Value>
Argus_Status adopt_record(Record** out, Result<Value> result) noexcept {
    if (!is_success(result)) return status(result.error);
    *out = allocate_record<Record>();
    if (*out == nullptr) {
        destroy(&result.value);
        return out_of_memory();
    }
    (*out)->value = result.value;
    return ARGUS_OK;
}

template <auto Load, typename Record>
Argus_Status load_record(const char* path, Record** out) noexcept {
    if (out == nullptr) return invalid("Missing output handle!");
    *out = nullptr;
    if (path == nullptr) return invalid("Missing input path!");
    return adopt_record(out,
                        Load(nostd::String_View{path}, MIMALLOC_ALLOCATOR));
}

template <auto Save, typename Record>
Argus_Status save_record(const Record* config, const char* path) noexcept {
    if (config == nullptr || path == nullptr) {
        return invalid("Missing configuration or output path!");
    }
    return status(Save(config->value, nostd::String_View{path}).error);
}

template <typename Record>
void destroy_record(Record* record) noexcept {
    if (record == nullptr) return;
    destroy(&record->value);
    free_record(record);
}

}

Argus_Status argus_load_scene_config(const char* path,
                                            Argus_Scene_Config** out) noexcept {
    return load_record<load_scene_config>(path, out);
}

Argus_Status argus_save_scene_config(const Argus_Scene_Config* config,
                                            const char* path) noexcept {
    return save_record<save_scene_config>(config, path);
}

void argus_destroy_scene_config(Argus_Scene_Config* config) noexcept {
    destroy_record(config);
}

Argus_Status argus_validate_scene_config(
    const Argus_Scene_Config* config) noexcept {
    if (config == nullptr) return invalid("Missing scene configuration!");
    return status(validate_scene_config(config->value).error);
}

Argus_Status argus_import_device_preset(Argus_Scene_Config* config,
                                               const char* path,
                                               const char* id) noexcept {
    if (config == nullptr || path == nullptr || id == nullptr) {
        return invalid(
            "Missing scene configuration, preset path, or device ID!");
    }
    return status(import_device_preset(&config->value, nostd::String_View{path},
                                       nostd::String_View{id})
                      .error);
}

Argus_Status argus_load_lidar_config(const char* path,
                                            Argus_Lidar_Config** out) noexcept {
    return load_record<load_lidar_config>(path, out);
}

Argus_Status argus_save_lidar_config(const Argus_Lidar_Config* config,
                                            const char* path) noexcept {
    return save_record<save_lidar_config>(config, path);
}

void argus_destroy_lidar_config(Argus_Lidar_Config* config) noexcept {
    destroy_record(config);
}

Argus_Status argus_load_mirror_config(
    const char* path, Argus_Mirror_Config** out) noexcept {
    return load_record<load_mirror_config>(path, out);
}

Argus_Status argus_save_mirror_config(const Argus_Mirror_Config* config,
                                             const char* path) noexcept {
    return save_record<save_mirror_config>(config, path);
}

void argus_destroy_mirror_config(Argus_Mirror_Config* config) noexcept {
    destroy_record(config);
}

Argus_Status argus_load_ray_pattern(const char* path,
                                           Argus_Ray_Pattern** out) noexcept {
    return load_record<load_ray_pattern>(path, out);
}

Argus_Status argus_create_ray_pattern(const Argus_Lidar_Config* config,
                                             Argus_Ray_Pattern** out) noexcept {
    if (out == nullptr) return invalid("Missing pattern output!");
    *out = nullptr;
    if (config == nullptr) return invalid("Missing LiDAR configuration!");
    return adopt_record(
        out, create_ray_pattern(config->value.pattern, MIMALLOC_ALLOCATOR));
}

Argus_Status argus_copy_ray_pattern(const Argus_Ray_Pattern* pattern,
                                           Argus_Float3* out,
                                           size_t* count) noexcept {
    if (pattern == nullptr || count == nullptr) {
        return invalid("Missing ray pattern or direction count!");
    }
    const auto& directions = pattern->value.directions;
    if (out != nullptr) {
        if (*count < directions.size) {
            return invalid("Direction output array is too short!");
        }
        copy_to_c(out, directions);
    }
    *count = directions.size;
    return ARGUS_OK;
}

void argus_destroy_ray_pattern(Argus_Ray_Pattern* pattern) noexcept {
    destroy_record(pattern);
}
