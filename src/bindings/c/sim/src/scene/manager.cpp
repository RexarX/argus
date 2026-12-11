#include <argus/sim/scene/manager.h>

#include <binding.hpp>
#include <id_binding.hpp>
#include <argus/sim/id.h>
#include <sim_binding.hpp>

#include <argus/sim/instance.h>
#include <argus/sim/scene/scene.h>
#include <argus/types.h>
#include <argus/error.hpp>
#include <argus/sim/instance.hpp>
#include <argus/sim/scene/manager.hpp>
#include <argus/sim/scene/scene.hpp>
#include <argus/sim/slot_map.hpp>

#include <nostd/types.hpp>

#include <cstddef>
#include <cstdint>

using namespace argus;
using namespace argus::binding;

namespace {

Argus_Status copy_geometry(Geometry_Scene* geometry,
                           const Argus_Mesh_View* meshes,
                           usize count) noexcept {
    if (!valid_span(meshes, count)) return invalid("Missing scene meshes!");
    if (!allocate(&geometry->meshes, count)) return out_of_memory();
    for (usize i = 0; i < count; ++i) {
        auto result = copy_mesh(&geometry->meshes[i], meshes[i]);
        if (result != ARGUS_OK) return result;
    }
    return ARGUS_OK;
}

}

Argus_Status argus_sim_create_scene_manager(
    Argus_Scene_Manager** out) noexcept {
    auto result = make_handle(out);
    if (result == ARGUS_OK) (*out)->value = sim::create_scene_manager_with();
    return result;
}

void argus_sim_destroy_scene_manager(Argus_Scene_Manager* manager) noexcept {
    if (manager == nullptr) return;
    sim::destroy(&manager->value);
    free_record(manager);
}

Argus_Status argus_sim_load_scene(Argus_Scene_Manager* manager,
                                  const Argus_Mesh_View* meshes, size_t count,
                                  Argus_Id* out) noexcept {
    if (manager == nullptr || out == nullptr) {
        return invalid("Missing manager or scene ID output!");
    }
    Geometry_Scene geometry;
    auto result = copy_geometry(&geometry, meshes, count);
    if (result == ARGUS_OK) {
        const auto loaded = sim::load_scene(&manager->value, geometry);
        result            = status(loaded.error);
        if (is_success(loaded)) *out = to_id(loaded.value);
    }
    destroy(&geometry);
    return result;
}

Argus_Status argus_sim_reload_scene(Argus_Scene_Manager* manager,
                                    Argus_Id scene,
                                    const Argus_Mesh_View* meshes,
                                    size_t count) noexcept {
    const auto id = from_id<sim::Scene_Handle>(scene);
    if (manager == nullptr || get(manager->value.scenes, id) == nullptr) {
        return invalid("Scene is not loaded!");
    }
    Geometry_Scene geometry;
    auto result = copy_geometry(&geometry, meshes, count);
    if (result == ARGUS_OK) {
        result = status(sim::reload_scene(&manager->value, id, geometry).error);
    }
    destroy(&geometry);
    return result;
}

bool argus_sim_unload_scene(Argus_Scene_Manager* manager,
                            Argus_Id scene) noexcept {
    return manager != nullptr &&
           sim::try_unload_scene(&manager->value,
                                 from_id<sim::Scene_Handle>(scene));
}

Argus_Status argus_sim_rebuild_trace(Argus_Scene_Manager* manager,
                                     const Argus_Instance* instance,
                                     Argus_Id scene) noexcept {
    const auto id = from_id<sim::Scene_Handle>(scene);
    if (manager == nullptr || instance == nullptr ||
        get(manager->value.scenes, id) == nullptr) {
        return invalid("Missing instance or loaded scene!");
    }
    return status(
        sim::rebuild_trace(&manager->value, instance->value, id).error);
}

bool argus_sim_has_mesh(const Argus_Scene_Manager* manager, Argus_Id scene,
                        Argus_Id mesh) noexcept {
    return manager != nullptr &&
           sim::has_mesh(manager->value, from_id<sim::Scene_Handle>(scene),
                         from_id<sim::Mesh_Handle>(mesh));
}

size_t argus_sim_get_mesh_count(const Argus_Scene_Manager* manager,
                                Argus_Id scene) noexcept {
    return manager == nullptr
               ? 0
               : sim::get_mesh_count(manager->value,
                                     from_id<sim::Scene_Handle>(scene));
}

Argus_Id argus_sim_get_mesh_id(const Argus_Scene_Manager* manager,
                               Argus_Id scene, uint32_t index) noexcept {
    if (index >= argus_sim_get_mesh_count(manager, scene)) return {};
    return to_id(sim::get_mesh_handle(
        manager->value, from_id<sim::Scene_Handle>(scene), index));
}

uint32_t argus_sim_get_scene_revision(const Argus_Scene_Manager* manager,
                                      Argus_Id scene) noexcept {
    return manager == nullptr
               ? 0
               : sim::get_scene_revision(manager->value,
                                         from_id<sim::Scene_Handle>(scene));
}

bool argus_sim_is_scene_dirty(const Argus_Scene_Manager* manager,
                              Argus_Id scene) noexcept {
    return manager != nullptr &&
           sim::is_scene_dirty(manager->value,
                               from_id<sim::Scene_Handle>(scene));
}

Argus_Status argus_sim_get_accel(const Argus_Scene_Manager* manager,
                                 Argus_Id scene, Argus_Scene** out) noexcept {
    if (out == nullptr) return invalid("Missing acceleration structure output");
    *out          = nullptr;
    const auto id = from_id<sim::Scene_Handle>(scene);
    if (manager == nullptr ||
        !sim::is_valid(sim::get_accel(manager->value, id))) {
        return invalid("No committed acceleration structure!");
    }
    auto result = make_handle(out);
    if (result == ARGUS_OK) {
        (*out)->manager = manager;
        (*out)->id      = id;
    }
    return result;
}
