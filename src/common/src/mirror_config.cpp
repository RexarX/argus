#include <argus/mirror_config.hpp>

#include <argus/error.hpp>
#include <argus/scene_config.hpp>

#include "json_reflect.hpp"

#include <nostd/mem/allocator.hpp>
#include <nostd/string.hpp>
#include <nostd/string_view.hpp>

namespace argus {

auto save_device_config(const Scene_Device_Config&, nostd::String_View) noexcept
    -> Result<void>;

auto load_mirror_config(nostd::String_View path,
                        nostd::Allocator allocator) noexcept
    -> Result<Mirror_Config> {
    const auto result = json_reflect::load_device_config(
        path, allocator, Scene_Device_Kind::MIRROR);
    return {.value = result.value.mirror, .error = result.error};
}

auto save_mirror_config(const Mirror_Config& config,
                        nostd::String_View path) noexcept -> Result<void> {
    Scene_Device_Config device{.kind = Scene_Device_Kind::MIRROR};
    device.mirror = config;
    return save_device_config(device, path);
}

void destroy(Mirror_Config* config) noexcept {
    if (config == nullptr) return;
    nostd::destroy(&config->display.path);
    nostd::destroy(&config->collider.path);
    *config = {};
}

namespace json_reflect {

void reflect_mirror(Codec* codec, Object* object,
                    Mirror_Config* config) noexcept {
    field(codec, object, "width", &config->mirror_size.width);
    field(codec, object, "height", &config->mirror_size.height);
}

}

}
