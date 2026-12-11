#include <bind.hpp>
#include <numpy_binding.hpp>

#include <argus/allocator.hpp>
#include <argus/version.hpp>

#include <nostd/mem/allocator.hpp>
#include <nostd/mem/common.hpp>
#include <nostd/types.hpp>

#include <pybind11/cast.h>
#include <pybind11/numpy.h>
#include <pybind11/pybind11.h>
#include <pybind11/pytypes.h>

#include <new>

namespace py = pybind11;

namespace {

py::array reserve(py::ssize_t size, usize alignment) {
    if (size < 0 || alignment == 0 || (alignment & (alignment - 1)) != 0) {
        throw py::value_error(
            "Reserve requires a nonnegative size and power-of-two alignment!");
    }
    if (size == 0) return py::array_t<u8>(0);

    auto* memory = static_cast<u8*>(nostd::allocate(
        argus::MIMALLOC_ALLOCATOR, static_cast<usize>(size), alignment));
    if (memory == nullptr) throw std::bad_alloc{};
    return py::array_t<u8>(size, memory, argus::python::own_buffer(memory));
}

}

PYBIND11_MODULE(argus, module) {
    module.doc()               = "argus";
    module.attr("__path__")    = py::list();
    module.attr("__version__") = py::str(argus::version_string());

    using namespace py::literals;
    module.def("reserve", &reserve, "size"_a,
               "alignment"_a = nostd::DEFAULT_ALIGNMENT,
               "Allocate a zeroed byte buffer owned by NumPy.");
    argus::python::bind_log(&module);

#if defined(ARGUS_ENABLE_COMMON) || defined(ARGUS_ENABLE_SIM) || defined(ARGUS_ENABLE_ALGO)
    argus::python::bind_data(&module);
#endif

#ifdef ARGUS_ENABLE_COMMON
    argus::python::bind_common(&module);
#endif

#ifdef ARGUS_ENABLE_SIM
    auto sim = module.def_submodule("sim");
    argus::python::bind_sim(&sim);
#endif

#ifdef ARGUS_ENABLE_ALGO
    argus::python::bind_algo(&module);
#endif
}
