#include <bind.hpp>

#include <argus/log.hpp>

#include <nostd/assert.hpp>
#include <nostd/string_view.hpp>
#include <nostd/types.hpp>

#include <pybind11/cast.h>
#include <pybind11/conduit/wrap_include_python_h.h>
#include <pybind11/pybind11.h>
#include <pybind11/pytypes.h>

namespace pybind11::detail {

template <>
struct type_caster<nostd::String_View> {
    bool load(handle source, bool) {
        if (!PyUnicode_Check(source.ptr())) return false;
        Py_ssize_t size  = 0;
        const auto* data = PyUnicode_AsUTF8AndSize(source.ptr(), &size);
        if (data == nullptr) throw error_already_set{};
        value = nostd::create_string_view(data, static_cast<usize>(size));
        return true;
    }

    static handle cast(nostd::String_View source, return_value_policy, handle) {
        return str(source.data == nullptr ? "" : source.data, source.size)
            .release();
    }

    PYBIND11_TYPE_CASTER(nostd::String_View, const_name("str"));
};

}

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

    module->def("log", [](argus::log::Level level, nostd::String_View message) {
        argus::log::log(level, message);
    });
    module->def("trace",
                [](nostd::String_View message) { argus::log::trace(message); });
    module->def("debug",
                [](nostd::String_View message) { argus::log::debug(message); });
    module->def("info",
                [](nostd::String_View message) { argus::log::info(message); });
    module->def("warn",
                [](nostd::String_View message) { argus::log::warn(message); });
    module->def("error",
                [](nostd::String_View message) { argus::log::error(message); });
    module->def("critical", [](nostd::String_View message) {
        argus::log::critical(message);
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
