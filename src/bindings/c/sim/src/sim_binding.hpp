#pragma once

#include <binding.hpp>

#include <argus/sim/instance.h>
#include <argus/sim/scene/manager.h>
#include <argus/sim/scene/scene.h>
#include <argus/types.h>
#include <argus/sim/instance.hpp>
#include <argus/sim/scene/manager.hpp>
#include <argus/sim/scene/scene.hpp>

struct Argus_Instance {
    argus::sim::Instance value;
};

struct Argus_Scene {
    argus::sim::Scene value;
    const Argus_Scene_Manager* manager = nullptr;
    argus::sim::Scene_Handle id;
    Argus_Trace_Callback trace = nullptr;
    void* user                 = nullptr;
};

struct Argus_Scene_Manager {
    argus::sim::Scene_Manager value;
};

namespace argus::binding {

template <typename T>
inline Argus_Status make_handle(T** out) noexcept {
    if (out == nullptr) return invalid("Missing handle output!");
    *out = allocate_record<T>();
    return *out != nullptr ? ARGUS_OK : out_of_memory();
}

inline sim::Scene get_native_scene(const Argus_Scene* scene) noexcept {
    if (scene == nullptr) return {};
    if (scene->manager == nullptr) return scene->value;
    return sim::get_accel(scene->manager->value, scene->id);
}

}
