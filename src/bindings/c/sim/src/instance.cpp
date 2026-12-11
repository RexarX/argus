#include <argus/sim/instance.h>

#include <binding.hpp>
#include <sim_binding.hpp>

#include <argus/sim/backend.h>
#include <argus/types.h>
#include <argus/error.hpp>
#include <argus/sim/backend.hpp>
#include <argus/sim/instance.hpp>

using namespace argus;
using namespace argus::binding;

Argus_Status argus_sim_create_instance(Argus_Instance** out) noexcept {
    if (out == nullptr) return invalid("Missing instance output");
    *out              = nullptr;
    const auto result = sim::preferred_backend();
    if (!is_success(result)) return status(result.error);
    return argus_sim_create_instance_for(
        static_cast<Argus_Backend>(result.value), out);
}

Argus_Status argus_sim_create_instance_for(Argus_Backend backend,
                                           Argus_Instance** out) noexcept {
    if (out == nullptr) return invalid("Missing instance output!");
    *out = nullptr;
    if (backend > ARGUS_BACKEND_USER_CALLBACK) {
        return invalid("Unknown tracing backend!");
    }
    auto result = sim::create_instance(static_cast<sim::Backend>(backend));
    if (!is_success(result)) return status(result.error);
    const auto created = make_handle(out);
    if (created != ARGUS_OK) {
        sim::destroy(result.value);
        return created;
    }
    (*out)->value = result.value;
    return ARGUS_OK;
}

void argus_sim_destroy_instance(Argus_Instance* instance) noexcept {
    if (instance == nullptr) return;
    sim::destroy(instance->value);
    free_record(instance);
}

Argus_Status argus_sim_instance_backend(const Argus_Instance* instance,
                                        Argus_Backend* out) noexcept {
    if (instance == nullptr || out == nullptr) {
        return invalid("Missing instance or backend output!");
    }
    *out = static_cast<Argus_Backend>(sim::backend_of(instance->value));
    return ARGUS_OK;
}
