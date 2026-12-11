#pragma once

#include <pybind11/pybind11.h>

namespace argus::python {

void bind_log(pybind11::module_* module);
void bind_data(pybind11::module_* module);
void bind_algo(pybind11::module_* module);
void bind_common(pybind11::module_* module);
void bind_sim(pybind11::module_* module);

}
