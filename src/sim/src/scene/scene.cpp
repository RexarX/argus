#include <argus/sim/scene/scene.hpp>

#include <argus/error.hpp>
#include <argus/sim/backend.hpp>
#include <argus/sim/instance.hpp>
#include <dispatch.hpp>

#include <nostd/assert.hpp>
#include <nostd/slice.hpp>

namespace argus::sim {

namespace {

[[nodiscard]] auto as_scene(Result<void*> created) noexcept -> Result<Scene> {
    if (!is_success(created)) [[unlikely]] {
        return {.error = created.error};
    }
    NOSTD_ASSERT(created.value != nullptr);
    return {.value = {.ptr = created.value}};
}

}

Backend backend_of(Scene scene) noexcept {
    NOSTD_ASSERT(scene.ptr != nullptr);
    const Backend_VTable* table = table_of(scene);
    NOSTD_ASSERT(table != nullptr);
    return table->backend;
}

auto create_scene(Instance instance, const Mesh_View& mesh) noexcept
    -> Result<Scene> {
    NOSTD_ASSERT(instance.ptr != nullptr);

    const Backend_VTable* table = table_of(instance);
    NOSTD_ASSERT(table != nullptr, "Unknown instance backend!");
    if (table->create_scene == nullptr) [[unlikely]] {
        return {.error = fail(Error::UNSUPPORTED,
                              "Backend '%' does not support mesh scenes!",
                              to_string(table->backend))};
    }
    return as_scene(table->create_scene(instance.ptr, mesh));
}

auto create_scene(Instance instance, const User_Trace& trace) noexcept
    -> Result<Scene> {
    NOSTD_ASSERT(instance.ptr != nullptr);
    NOSTD_ASSERT(trace.trace != nullptr);

    const Backend_VTable* table = table_of(instance);
    NOSTD_ASSERT(table != nullptr, "Unknown instance backend!");
    if (table->create_user_scene == nullptr) [[unlikely]] {
        return {.error = fail(Error::UNSUPPORTED,
                              "Backend '%' does not support user trace scenes!",
                              to_string(table->backend))};
    }
    return as_scene(table->create_user_scene(instance.ptr, trace));
}

void destroy(Scene scene) noexcept {
    if (!is_valid(scene)) [[unlikely]] {
        return;
    }

    const Backend_VTable* table = table_of(scene);
    NOSTD_ASSERT(table != nullptr && table->destroy_scene != nullptr,
                 "Unknown scene backend: %!", to_string(table->backend));
    table->destroy_scene(scene.ptr);
}

auto trace(Scene scene, nostd::Slice<const Ray> rays,
           nostd::Slice<Hit> hits) noexcept -> Result<void> {
    NOSTD_ASSERT(scene.ptr != nullptr);
    NOSTD_ASSERT(rays.size == hits.size);

    const Backend_VTable* table = table_of(scene);
    NOSTD_ASSERT(table != nullptr && table->trace != nullptr,
                 "Unknown scene backend: %!", to_string(table->backend));
    return table->trace(scene.ptr, rays, hits);
}

}
