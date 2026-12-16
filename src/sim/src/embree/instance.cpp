#include <argus/sim/embree/instance.hpp>

#include <argus/allocator.hpp>
#include <argus/error.hpp>
#include <argus/log.hpp>
#include <argus/sim/embree/scene.hpp>
#include <argus/types.hpp>
#include <dispatch.hpp>

#include <embree4/rtcore.h>

#include <nostd/mem/allocator.hpp>
#include <nostd/slice.hpp>

namespace argus::sim::embree {

namespace {

void log_embree_error(void* /*user*/, RTCError code,
                      const char* message) noexcept {
    log::error("Embree RTC error %: %", static_cast<int>(code),
               message != nullptr ? message : "");
}

auto create_instance_thunk() noexcept -> Result<void*> {
    auto created = create_instance();
    if (!is_success(created)) [[unlikely]] {
        return {.error = created.error};
    }
    return {.value = created.value};
}

void destroy_thunk(void* instance) noexcept {
    destroy(static_cast<Instance*>(instance));
}

auto create_scene_thunk(void* instance, const Mesh_View& mesh) noexcept
    -> Result<void*> {
    auto built = create_scene(static_cast<Instance*>(instance), mesh);
    if (!is_success(built)) [[unlikely]] {
        return {.error = built.error};
    }
    return {.value = built.value};
}

void destroy_scene_thunk(void* scene) noexcept {
    destroy(static_cast<Scene*>(scene));
}

auto trace_thunk(void* scene, nostd::Slice<const Ray> rays,
                 nostd::Slice<Hit> hits) noexcept -> Result<void> {
    return trace(static_cast<Scene*>(scene), rays, hits);
}

}

extern const Backend_VTable TABLE = {
    .create_instance   = &create_instance_thunk,
    .destroy_instance  = &destroy_thunk,
    .create_scene      = &create_scene_thunk,
    .create_user_scene = nullptr,
    .destroy_scene     = &destroy_scene_thunk,
    .trace             = &trace_thunk,
    .backend           = Backend::EMBREE,
};

auto create_instance() noexcept -> Result<Instance*> {
    RTCDeviceTy* rtc = rtcNewDevice(nullptr);
    if (rtc == nullptr) [[unlikely]] {
        return {.error = fail(Error::OUT_OF_MEMORY, "rtcNewDevice failed!")};
    }
    rtcSetDeviceErrorFunction(rtc, log_embree_error, nullptr);

    auto* native = nostd::allocate_array<Instance>(get_default_allocator(), 1);
    if (native == nullptr) [[unlikely]] {
        rtcReleaseDevice(rtc);
        return {.error = fail(Error::OUT_OF_MEMORY,
                              "Embree instance allocation failed!")};
    }

    native->table = &TABLE;
    native->rtc   = rtc;
    return {.value = native};
}

void destroy(Instance* instance) noexcept {
    if (instance == nullptr) [[unlikely]] {
        return;
    }

    if (instance->rtc != nullptr) [[likely]] {
        rtcReleaseDevice(instance->rtc);
        instance->rtc = nullptr;
    }
    nostd::free(get_default_allocator(), instance);
}

}
