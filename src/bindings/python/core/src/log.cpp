#include <argus/detail/nostd_types.hpp>

#include <argus/log.hpp>
#include <bind.hpp>

#include <nostd/assert.hpp>

#include <pybind11/pybind11.h>

#include <string_view>

namespace py = pybind11;

namespace {

PyObject* g_logger     = nullptr;
PyObject* g_level_type = nullptr;

void python_log_thunk(argus::log::Level level,
                      nostd::String_View message) noexcept {
    const PyGILState_STATE gil = PyGILState_Ensure();
    if (g_logger != nullptr) {
        PyObject* error_type  = nullptr;
        PyObject* error_value = nullptr;
        PyObject* traceback   = nullptr;
        PyErr_Fetch(&error_type, &error_value, &traceback);
        PyObject* callback = g_logger;
        Py_INCREF(callback);
        PyObject* severity =
            PyObject_CallFunction(g_level_type, "i", static_cast<int>(level));
        PyObject* text =
            severity != nullptr
                ? PyUnicode_FromStringAndSize(
                      message.data, static_cast<Py_ssize_t>(message.size))
                : nullptr;
        PyObject* result = text != nullptr
                               ? PyObject_CallFunctionObjArgs(
                                     callback, severity, text, nullptr)
                               : nullptr;
        Py_XDECREF(result);
        Py_XDECREF(text);
        Py_XDECREF(severity);
        Py_DECREF(callback);
        PyErr_Restore(error_type, error_value, traceback);
    }
    PyGILState_Release(gil);
}

void reset_logger() noexcept {
    argus::log::reset_custom_logger();
    Py_CLEAR(g_logger);
}

}

void argus::python::bind_log(py::module_* module) {
    NOSTD_ASSERT(module != nullptr);

    py::enum_<argus::log::Level>(*module, "Level")
        .value("Trace", argus::log::Level::TRACE)
        .value("Debug", argus::log::Level::DEBUG)
        .value("Info", argus::log::Level::INFO)
        .value("Warn", argus::log::Level::WARN)
        .value("Error", argus::log::Level::ERROR_LEVEL)
        .value("Critical", argus::log::Level::CRITICAL);

    g_level_type = module->attr("Level").ptr();
    Py_INCREF(g_level_type);
    module->attr("_logger_cleanup") =
        py::capsule(static_cast<void*>(&g_logger), [](void*) {
            reset_logger();
            Py_CLEAR(g_level_type);
        });

    module->def("log", [](argus::log::Level level, std::string_view message) {
        argus::log::log(
            level, nostd::create_string_view(message.data(), message.size()));
    });
    module->def("trace", [](std::string_view message) {
        argus::log::trace(
            nostd::create_string_view(message.data(), message.size()));
    });
    module->def("debug", [](std::string_view message) {
        argus::log::debug(
            nostd::create_string_view(message.data(), message.size()));
    });
    module->def("info", [](std::string_view message) {
        argus::log::info(
            nostd::create_string_view(message.data(), message.size()));
    });
    module->def("warn", [](std::string_view message) {
        argus::log::warn(
            nostd::create_string_view(message.data(), message.size()));
    });
    module->def("error", [](std::string_view message) {
        argus::log::error(
            nostd::create_string_view(message.data(), message.size()));
    });
    module->def("critical", [](std::string_view message) {
        argus::log::critical(
            nostd::create_string_view(message.data(), message.size()));
    });

    module->def("set_logger", [](py::object callback) {
        if (callback.is_none()) {
            reset_logger();
            return;
        }
        if (!PyCallable_Check(callback.ptr())) {
            const py::function checked(callback);
            callback = checked;
        }
        Py_INCREF(callback.ptr());
        Py_XSETREF(g_logger, callback.ptr());
        argus::log::set_custom_logger(&python_log_thunk);
    });
    module->def("reset_logger", &reset_logger);
}
