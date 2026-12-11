#include <python_binding.hpp>
#include "sim_bindings.hpp"

#include <argus/sim/backend.hpp>

#include <pybind11/numpy.h>
#include <pybind11/pybind11.h>
#include <pybind11/pytypes.h>

#include <nostd/slice.hpp>
#include <nostd/types.hpp>

namespace argus::python::sim {

namespace {

py::array get_backends(nostd::Slice<const ::argus::sim::Backend> values) {
    py::array_t<u8> output(static_cast<py::ssize_t>(values.size));
    for (usize i = 0; i < values.size; ++i) {
        output.mutable_data()[i] = static_cast<u8>(values[i]);
    }
    return output;
}

}

void bind_backend(py::module_& m) {
    m.attr("EMBREE") = static_cast<u8>(::argus::sim::Backend::EMBREE);
    m.attr("USER_CALLBACK") =
        static_cast<u8>(::argus::sim::Backend::USER_CALLBACK);

    m.def("compiled_backends",
          [] { return get_backends(::argus::sim::compiled_backends()); });
    m.def("available_backends",
          [] { return get_backends(::argus::sim::available_backends()); });
    m.def("preferred_backend", [] {
        return static_cast<u8>(checked(::argus::sim::preferred_backend()));
    });
}

}
