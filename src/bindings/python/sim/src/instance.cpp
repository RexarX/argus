#include <python_binding.hpp>
#include "sim_bindings.hpp"

#include <argus/sim/backend.hpp>
#include <argus/sim/instance.hpp>

#include <nostd/types.hpp>

#include <pybind11/cast.h>
#include <pybind11/pybind11.h>
#include <pybind11/pytypes.h>

namespace argus::python::sim {

void bind_instance(py::module_& m) {
    using namespace py::literals;

    m.def(
        "create_instance",
        [](py::object backend) {
            using ::argus::sim::Instance;
            const auto instance = [&] {
                if (backend.is_none())
                    return checked(::argus::sim::create_instance());
                const auto value =
                    static_cast<::argus::sim::Backend>(backend.cast<u8>());
                require(value < ::argus::sim::Backend::COUNT,
                        "Unknown tracing backend");
                return checked(::argus::sim::create_instance(value));
            }();
            return own(
                instance, INSTANCE, +[](Instance* value) noexcept {
                    ::argus::sim::destroy(*value);
                });
        },
        "backend"_a = py::none(),
        "Open the preferred or requested tracing backend.");
    m.def(
        "instance_backend",
        [](const py::capsule& handle) {
            return static_cast<u8>(::argus::sim::backend_of(
                *get<::argus::sim::Instance>(handle, INSTANCE)));
        },
        "instance"_a);
}

}
