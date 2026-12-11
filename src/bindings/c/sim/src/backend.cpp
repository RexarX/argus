#include <argus/sim/backend.h>

#include <binding.hpp>

#include <argus/types.h>
#include <argus/error.hpp>
#include <argus/sim/backend.hpp>

#include <nostd/math.hpp>
#include <nostd/slice.hpp>
#include <nostd/types.hpp>

#include <cstddef>

using namespace argus;
using namespace argus::binding;

namespace {

usize copy_backends(nostd::Slice<const sim::Backend> values, Argus_Backend* out,
                    usize capacity) noexcept {
    if (out != nullptr) {
        for (usize i = 0; i < nostd::min(values.size, capacity); ++i) {
            out[i] = static_cast<Argus_Backend>(values[i]);
        }
    }
    return values.size;
}

}

size_t argus_sim_compiled_backends(Argus_Backend* out,
                                   size_t capacity) noexcept {
    return copy_backends(sim::compiled_backends(), out, capacity);
}

size_t argus_sim_available_backends(Argus_Backend* out,
                                    size_t capacity) noexcept {
    return copy_backends(sim::available_backends(), out, capacity);
}

Argus_Status argus_sim_preferred_backend(Argus_Backend* out) noexcept {
    if (out == nullptr) return invalid("Missing preferred backend output!");
    const auto result = sim::preferred_backend();
    if (is_success(result)) *out = static_cast<Argus_Backend>(result.value);
    return status(result.error);
}
