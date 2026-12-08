#include <argus/lidar_config.hpp>

#include <argus/error.hpp>
#include <argus/scene_config.hpp>

#include <nostd/mem/allocator.hpp>
#include <nostd/string.hpp>
#include <nostd/string_view.hpp>

#include "json_reflect.hpp"

namespace argus {

auto save_device_config(const Scene_Device_Config&, nostd::String_View) noexcept
    -> Result<void>;

auto load_lidar_config(nostd::String_View path,
                       nostd::Allocator allocator) noexcept
    -> Result<Lidar_Config> {
    const auto result = json_reflect::load_device_config(
        path, allocator, Scene_Device_Kind::LIDAR);
    return {.value = result.value.lidar, .error = result.error};
}

auto save_lidar_config(const Lidar_Config& config,
                       nostd::String_View path) noexcept -> Result<void> {
    Scene_Device_Config device{.kind = Scene_Device_Kind::LIDAR};
    device.lidar = config;
    return save_device_config(device, path);
}

void destroy(Lidar_Config* config) noexcept {
    if (config == nullptr) return;
    nostd::destroy(&config->display.path);
    nostd::destroy(&config->collider.path);
    nostd::destroy(&config->pattern.path);
    *config = {};
}

namespace json_reflect {

void reflect_lidar(Codec* codec, Object* object,
                   Lidar_Config* config) noexcept {
    field(codec, object, "pattern", &config->pattern);
    field(codec, object, "range", &config->range);
    field(codec, object, "scan_angle_scale", &config->scan_angle_scale, false);
}

}

}
