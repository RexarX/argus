#include <argus/sim/instance.hpp>

#include <argus/error.hpp>
#include <argus/sim/backend.hpp>
#include <argus/sim/scene/scene.hpp>
#include <dispatch.hpp>
#include <nostd/mem/allocator.hpp>

#include <argus/allocator.hpp>
#include <nostd/assert.hpp>
#include <nostd/slice.hpp>

namespace argus::sim {

namespace callback {

extern const Backend_VTable TABLE;

}

namespace {

struct Callback_Instance {
    const Backend_VTable* table = nullptr;
};

struct Callback_Scene {
    const Backend_VTable* table = nullptr;
    User_Trace::Function trace  = nullptr;
    void* user                  = nullptr;
};

auto create_callback_instance() noexcept -> Result<void*>;
void destroy_callback_instance(void* instance) noexcept;

auto create_user_scene(void* instance, const User_Trace& trace) noexcept
    -> Result<void*>;

void destroy_scene(void* scene) noexcept;
auto trace_callback(void* scene, nostd::Slice<const Ray> rays,
                    nostd::Slice<Hit> hits) noexcept -> Result<void>;

auto create_callback_instance() noexcept -> Result<void*> {
    auto* created =
        nostd::allocate_array<Callback_Instance>(get_default_allocator(), 1);
    if (created == nullptr) [[unlikely]] {
        return {.error = fail(Error::OUT_OF_MEMORY,
                              "Callback backend instance allocation failed!")};
    }
    created->table = &callback::TABLE;
    return {.value = created};
}

void destroy_callback_instance(void* instance) noexcept {
    nostd::free(get_default_allocator(),
                static_cast<Callback_Instance*>(instance));
}

auto create_user_scene(void* instance, const User_Trace& trace) noexcept
    -> Result<void*> {
    NOSTD_ASSERT(instance != nullptr);
    NOSTD_ASSERT(trace.trace != nullptr);

    auto* scene =
        nostd::allocate_array<Callback_Scene>(get_default_allocator(), 1);
    if (scene == nullptr) [[unlikely]] {
        return {.error = fail(Error::OUT_OF_MEMORY,
                              "Callback backend scene allocation failed!")};
    }
    scene->table = &callback::TABLE;
    scene->trace = trace.trace;
    scene->user  = trace.user;
    return {.value = scene};
}

void destroy_scene(void* scene) noexcept {
    nostd::free(get_default_allocator(), static_cast<Callback_Scene*>(scene));
}

auto trace_callback(void* scene, nostd::Slice<const Ray> rays,
                    nostd::Slice<Hit> hits) noexcept -> Result<void> {
    auto* callback = static_cast<Callback_Scene*>(scene);
    NOSTD_ASSERT(callback != nullptr);
    NOSTD_ASSERT(callback->trace != nullptr);
    return callback->trace(callback->user, rays, hits);
}

}

namespace callback {

extern const Backend_VTable TABLE{
    .create_instance   = &create_callback_instance,
    .destroy_instance  = &destroy_callback_instance,
    .create_scene      = nullptr,
    .create_user_scene = &create_user_scene,
    .destroy_scene     = &destroy_scene,
    .trace             = &trace_callback,
    .backend           = Backend::USER_CALLBACK,
};

}

}
