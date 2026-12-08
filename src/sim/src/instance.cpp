#include <argus/sim/instance.hpp>

#include <argus/error.hpp>
#include <argus/sim/backend.hpp>
#include <dispatch.hpp>

#include <nostd/assert.hpp>

namespace argus::sim {

Backend backend_of(Instance instance) noexcept {
    NOSTD_ASSERT(instance.ptr != nullptr);
    const Backend_VTable* table = table_of(instance);
    NOSTD_ASSERT(table != nullptr);
    return table->backend;
}

auto create_instance() noexcept -> Result<Instance> {
    const auto preferred = preferred_backend();
    if (!is_success(preferred)) [[unlikely]] {
        return {.error = preferred.error};
    }
    return create_instance(preferred.value);
}

auto create_instance(Backend backend) noexcept -> Result<Instance> {
    if (!available(backend)) [[unlikely]] {
        return {.error =
                    fail(Error::UNSUPPORTED, "Backend '%' is not available!",
                         to_string(backend))};
    }

    const Backend_VTable* table = backend_table(backend);
    if (table == nullptr || table->create_instance == nullptr) [[unlikely]] {
        return {.error = fail(Error::UNSUPPORTED,
                              "Backend '%' cannot create instances!",
                              to_string(backend))};
    }

    auto created = table->create_instance();
    if (!is_success(created)) [[unlikely]] {
        return {.error = created.error};
    }
    NOSTD_ASSERT(created.value != nullptr);
    return {.value = {.ptr = created.value}};
}

void destroy(Instance instance) noexcept {
    if (!is_valid(instance)) [[unlikely]] {
        return;
    }

    const Backend_VTable* table = table_of(instance);
    NOSTD_ASSERT(table != nullptr && table->destroy_instance != nullptr,
                 "Unknown instance backend: %!", to_string(table->backend));
    table->destroy_instance(instance.ptr);
}

}
