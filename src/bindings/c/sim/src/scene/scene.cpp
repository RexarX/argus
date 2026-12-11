#include <argus/sim/scene/scene.h>

#include <binding.hpp>
#include <sim_binding.hpp>
#include <validation.hpp>

#include <argus/sim/backend.h>
#include <argus/sim/instance.h>
#include <argus/types.h>
#include <argus/error.hpp>
#include <argus/sim/instance.hpp>
#include <argus/sim/scene/scene.hpp>
#include <argus/types.hpp>

#include <nostd/array.hpp>
#include <nostd/slice.hpp>
#include <nostd/types.hpp>

#include <cstddef>

using namespace argus;
using namespace argus::binding;

namespace {

Result<void> user_trace(void* context, nostd::Slice<const Ray> rays,
                        nostd::Slice<Hit> hits) noexcept {
    auto* scene = static_cast<Argus_Scene*>(context);
    nostd::Array<Argus_Ray> input;
    nostd::Array<Argus_Hit> output;
    if (!allocate(&input, rays.size) || !allocate(&output, hits.size)) {
        nostd::destroy(&input);
        nostd::destroy(&output);
        return {.error = static_cast<Error>(out_of_memory())};
    }
    copy_to_c(input.data, rays);
    auto result = scene->trace(scene->user, input.data, output.data, rays.size);
    if (result == ARGUS_OK) {
        for (usize i = 0; i < hits.size; ++i) {
            hits[i] = from_c(output[i]);
        }
    } else {
        const auto error = result <= ARGUS_INVALID ? static_cast<Error>(result)
                                                   : Error::INVALID;
        result           = status(fail(error, "User trace callback failed"));
    }
    nostd::destroy(&input);
    nostd::destroy(&output);
    return {.error = static_cast<Error>(result)};
}

}

Argus_Status argus_sim_create_scene(const Argus_Instance* instance,
                                    Argus_Mesh_View mesh,
                                    Argus_Scene** out) noexcept {
    if (out == nullptr) return invalid("Missing scene output");
    *out = nullptr;
    if (instance == nullptr) return invalid("Missing tracing instance");
    Mesh native;
    auto result = copy_mesh(&native, mesh);
    if (result == ARGUS_OK) {
        const auto created =
            sim::create_scene(instance->value, create_view(native));
        result = status(created.error);
        if (is_success(created)) {
            result = make_handle(out);
            if (result == ARGUS_OK) {
                (*out)->value = created.value;
            } else {
                sim::destroy(created.value);
            }
        }
    }
    destroy(&native);
    return result;
}

Argus_Status argus_sim_create_callback_scene(const Argus_Instance* instance,
                                             Argus_Trace_Callback trace,
                                             void* user,
                                             Argus_Scene** out) noexcept {
    if (out == nullptr) return invalid("Missing scene output");
    *out = nullptr;
    if (instance == nullptr || trace == nullptr) {
        return invalid("Missing instance or trace callback!");
    }
    auto result = make_handle(out);
    if (result != ARGUS_OK) return result;
    (*out)->trace = trace;
    (*out)->user  = user;
    const auto created =
        sim::create_scene(instance->value, sim::User_Trace{user_trace, *out});
    if (is_success(created)) {
        (*out)->value = created.value;
    } else {
        free_record(*out);
        *out = nullptr;
    }
    return status(created.error);
}

void argus_sim_destroy_scene(Argus_Scene* scene) noexcept {
    if (scene == nullptr) return;
    if (scene->manager == nullptr) sim::destroy(scene->value);
    free_record(scene);
}

Argus_Status argus_sim_scene_backend(const Argus_Scene* scene,
                                     Argus_Backend* out) noexcept {
    const auto native = get_native_scene(scene);
    if (!sim::is_valid(native) || out == nullptr) {
        return invalid("Missing scene or backend output!");
    }
    *out = static_cast<Argus_Backend>(sim::backend_of(native));
    return ARGUS_OK;
}

Argus_Status argus_sim_trace(const Argus_Scene* scene, const Argus_Ray* rays,
                             size_t count, Argus_Hit* hits) noexcept {
    const auto native = get_native_scene(scene);
    if (!sim::is_valid(native) || !valid_span(hits, count)) {
        return invalid("Missing scene or hits!");
    }
    nostd::Array<Ray> input;
    nostd::Array<Hit> output;
    auto result = copy_from_c(&input, rays, count);
    if (result == ARGUS_OK) {
        for (const auto& ray : input) {
            if (!valid_ray(ray)) {
                result = invalid("Invalid ray origin, direction, or range!");
                break;
            }
        }
    }
    if (result == ARGUS_OK) {
        if (!allocate(&output, count)) {
            result = out_of_memory();
        } else {
            result = status(sim::trace(native, input, output).error);
        }
    }
    if (result == ARGUS_OK) copy_to_c(hits, output);
    nostd::destroy(&input);
    nostd::destroy(&output);
    return result;
}
