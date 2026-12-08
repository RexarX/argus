
#include <argus/detail/nostd_types.hpp>

#include <pybind11/pybind11.h>
#include <bind.hpp>

#include <nostd/assert.hpp>

namespace py = pybind11;

void argus::python::bind_algo(py::module_* module) {
    NOSTD_ASSERT(module != nullptr);
    module->doc() = "argus algorithm bindings";
    module->def("library_name", [] { return "argus::algo"; });
}
