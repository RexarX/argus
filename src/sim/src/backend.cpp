#include <argus/sim/backend.hpp>

#include <argus/detail/nostd_types.hpp>
#include <argus/error.hpp>
#include <dispatch.hpp>

#include <nostd/slice.hpp>

namespace argus::sim {

namespace {

struct Backend_List {
    usize count                  = 0;
    Backend items[BACKEND_COUNT] = {};
};

[[nodiscard]] const Backend_List& compiled() noexcept {
    static const Backend_List list = [] {
        Backend_List out;
        for (usize i = 0; i < BACKEND_COUNT; ++i) {
            const auto backend = static_cast<Backend>(i);
            if (backend_table(backend) != nullptr) {
                out.items[out.count++] = backend;
            }
        }
        return out;
    }();
    return list;
}

}

namespace callback {

extern const Backend_VTable TABLE;

}

#ifdef ARGUS_ENABLE_EMBREE_BACKEND
namespace embree {

extern const Backend_VTable TABLE;

}
#endif

const Backend_VTable* backend_table(Backend backend) noexcept {
    switch (backend) {
        using enum Backend;
        case EMBREE:
#ifdef ARGUS_ENABLE_EMBREE_BACKEND
            return &embree::TABLE;
#else
            return nullptr;
#endif
        case USER_CALLBACK:
            return &callback::TABLE;
        case COUNT:
            break;
    }
    return nullptr;
}

auto compiled_backends() noexcept -> nostd::Slice<const Backend> {
    const Backend_List& list = compiled();
    return {.data = list.items, .size = list.count};
}

auto available_backends() noexcept -> nostd::Slice<const Backend> {
    return compiled_backends();
}

auto preferred_backend() noexcept -> Result<Backend> {
    const auto available = available_backends();
    if (nostd::is_empty(available)) [[unlikely]] {
        return {.error = fail(Error::UNSUPPORTED,
                              "No simulation backends are compiled in!")};
    }
    return {.value = available[0]};
}

}
