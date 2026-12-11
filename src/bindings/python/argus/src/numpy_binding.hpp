#pragma once

#include <argus/detail/nostd_types.hpp>

#include <argus/allocator.hpp>
#include <argus/math.hpp>
#include <argus/mirror.hpp>
#include <argus/types.hpp>

#ifdef ARGUS_ENABLE_ALGO
#include <argus/bound.hpp>
#include <argus/target.hpp>
#ifdef ARGUS_ENABLE_SIM
#include <argus/placement.hpp>
#endif
#endif

#include <nostd/array.hpp>
#include <nostd/mem/allocator.hpp>
#include <nostd/mem/common.hpp>
#include <nostd/meta.hpp>
#include <nostd/slice.hpp>
#include <nostd/types.hpp>

#include <pybind11/cast.h>
#include <pybind11/conduit/wrap_include_python_h.h>
#include <pybind11/numpy.h>
#include <pybind11/pytypes.h>

#include <cstddef>
#include <new>

namespace argus::python {

namespace py = pybind11;

#ifdef ARGUS_ENABLE_SIM
struct Id {
    u32 index      = 0;
    u32 generation = 0;
};

struct Mesh_Ref {
    Id scene;
    Id mesh;
};
#endif

template <typename T>
inline constexpr int MATH_RANK = 0;

template <>
inline constexpr int MATH_RANK<Float3> = 1;

template <>
inline constexpr int MATH_RANK<Uint3> = 1;

template <>
inline constexpr int MATH_RANK<Orientation> = 1;

template <>
inline constexpr int MATH_RANK<Float3x3> = 2;

template <>
inline constexpr int MATH_RANK<Float4x4> = 2;

template <typename T>
inline constexpr int MATH_EXTENT = nostd::Is_Same<T, Float4x4> ? 4 : 3;

static_assert(sizeof(Float4x4) == 16 * sizeof(float), "Matrix must be packed!");
static_assert(sizeof(Float3) == 3 * sizeof(float), "Float3 must be packed!");
static_assert(sizeof(Uint3) == 3 * sizeof(u32), "Uint3 must be packed!");
static_assert(sizeof(Orientation) == 3 * sizeof(float),
              "Orientation must be packed");
static_assert(sizeof(Float3x3) == 9 * sizeof(float),
              "Rotation must be packed!");
static_assert(sizeof(bool) == 1, "NumPy booleans occupy one byte!");

template <typename T>
py::dtype scalar_dtype() {
    if constexpr (nostd::Is_Same<T, Uint3>) {
        return py::dtype::of<u32>();
    } else if constexpr (MATH_RANK<T> != 0) {
        return py::dtype::of<float>();
    } else {
        return py::dtype::of<T>();
    }
}

template <typename T>
py::dtype field_dtype() {
    if constexpr (MATH_RANK<T> == 1) {
        return py::dtype::from_args(
            py::make_tuple(scalar_dtype<T>(), py::make_tuple(3)));
    } else if constexpr (nostd::Is_Enum<T>) {
        static_assert(sizeof(T) == sizeof(u8),
                      "Record enums must occupy one byte!");
        return py::dtype::of<u8>();
    } else {
        return scalar_dtype<T>();
    }
}

struct Field {
    const char* name;
    py::dtype format;
    usize offset;
};

template <typename... Fields>
py::dtype record_dtype(usize size, const Fields&... fields) {
    py::list names, formats, offsets;
    (names.append(fields.name), ...);
    (formats.append(fields.format), ...);
    (offsets.append(fields.offset), ...);
    return py::dtype(names, formats, offsets, static_cast<py::ssize_t>(size));
}

#define ARGUS_FIELD(T, name)                                       \
    Field {                                                        \
        #name, field_dtype<decltype(T::name)>(), offsetof(T, name) \
    }
#define ARGUS_RECORD(T, ...)                         \
    template <>                                      \
    inline py::dtype scalar_dtype<T>() {             \
        return record_dtype(sizeof(T), __VA_ARGS__); \
    }

ARGUS_RECORD(Mirror, ARGUS_FIELD(Mirror, position),
             ARGUS_FIELD(Mirror, orientation),
             Field{"width", field_dtype<f32>(),
                   offsetof(Mirror, extent) + offsetof(Extent, width)},
             Field{"height", field_dtype<f32>(),
                   offsetof(Mirror, extent) + offsetof(Extent, height)})
ARGUS_RECORD(Ray, ARGUS_FIELD(Ray, origin), ARGUS_FIELD(Ray, direction),
             ARGUS_FIELD(Ray, max_distance))
ARGUS_RECORD(Hit, ARGUS_FIELD(Hit, position), ARGUS_FIELD(Hit, normal),
             ARGUS_FIELD(Hit, distance), ARGUS_FIELD(Hit, facing),
             ARGUS_FIELD(Hit, primitive), ARGUS_FIELD(Hit, mirror),
             ARGUS_FIELD(Hit, bounces), ARGUS_FIELD(Hit, hit))

#ifdef ARGUS_ENABLE_ALGO
ARGUS_RECORD(Bound, ARGUS_FIELD(Bound, min), ARGUS_FIELD(Bound, max))
ARGUS_RECORD(Target, ARGUS_FIELD(Target, min), ARGUS_FIELD(Target, max),
             ARGUS_FIELD(Target, index), ARGUS_FIELD(Target, subject),
             ARGUS_FIELD(Target, variable), ARGUS_FIELD(Target, bounded))
#ifdef ARGUS_ENABLE_SIM
ARGUS_RECORD(Placement_Limit, ARGUS_FIELD(Placement_Limit, variable),
             ARGUS_FIELD(Placement_Limit, bound))
ARGUS_RECORD(Placement_Anchor, ARGUS_FIELD(Placement_Anchor, triangle),
             ARGUS_FIELD(Placement_Anchor, u), ARGUS_FIELD(Placement_Anchor, v),
             ARGUS_FIELD(Placement_Anchor, mounted))
#endif
#endif
#ifdef ARGUS_ENABLE_SIM
ARGUS_RECORD(Id, ARGUS_FIELD(Id, index), ARGUS_FIELD(Id, generation))
ARGUS_RECORD(Mesh_Ref, ARGUS_FIELD(Mesh_Ref, scene),
             ARGUS_FIELD(Mesh_Ref, mesh))
#endif

#undef ARGUS_RECORD
#undef ARGUS_FIELD

struct Field_Span {
    usize offset;
    usize size;
    bool boolean;
};

inline void get_field_spans(nostd::Static_Array<Field_Span, 16>* spans,
                            const py::dtype& dtype, usize offset = 0) {
    if (!dtype.has_fields()) {
        nostd::append(spans,
                      Field_Span{offset, static_cast<usize>(dtype.itemsize()),
                                 dtype.kind() == 'b'});
        return;
    }
    const auto fields = dtype.attr("fields");
    const auto names  = dtype.attr("names");
    for (const auto& name : names) {
        const auto info = fields[name].cast<py::tuple>();
        get_field_spans(spans, py::reinterpret_borrow<py::dtype>(info[0]),
                        offset + info[1].cast<usize>());
    }
}

inline void copy_numpy(const py::dtype& dtype, void* output, const void* input,
                       usize count, usize item_size) {
    if (count == 0) return;
    if (!dtype.has_fields() && dtype.kind() != 'b') {
        nostd::copy_memory(output, input, count * item_size);
        return;
    }
    // Copy fields only. Padding stays zero and bools get a valid
    // representation.
    nostd::Static_Array<Field_Span, 16> spans;
    get_field_spans(&spans, dtype);
    nostd::fill_memory(output, 0, count * item_size);
    const auto* source = static_cast<const u8*>(input);
    auto* dest         = static_cast<u8*>(output);
    for (usize i = 0; i < count; ++i) {
        for (const auto& span : spans) {
            if (span.boolean) {
                dest[span.offset] = source[span.offset] != 0;
            } else {
                nostd::copy_memory(dest + span.offset, source + span.offset,
                                   span.size);
            }
        }
        source += item_size;
        dest += item_size;
    }
}

template <typename T>
py::array copy_numpy_array(const void* data, usize count, bool batch = true) {
    if (count > static_cast<nostd::usize>(PY_SSIZE_T_MAX) / sizeof(T)) {
        throw std::bad_alloc{};
    }
    const auto size  = static_cast<py::ssize_t>(count);
    const auto dtype = scalar_dtype<T>();
    const py::ssize_t dims[]{size, MATH_EXTENT<T>, MATH_EXTENT<T>};
    const auto* begin = batch ? dims : dims + 1;
    py::array result(dtype,
                     py::array::ShapeContainer(begin, dims + 1 + MATH_RANK<T>));
    auto* output = static_cast<u8*>(result.mutable_data());
    copy_numpy(dtype, output, data, count, sizeof(T));
    if constexpr (nostd::Is_Same<T, Hit>) {
        for (usize i = 0; i < count; ++i) {
            auto* record = output + i * sizeof(Hit);
            if (record[offsetof(Hit, hit)] == 0) {
                nostd::fill_memory(record, 0, sizeof(Hit));
            }
        }
    }
    return result;
}

template <typename T>
py::array to_numpy(const T* data, usize count, bool batch = true) {
    return copy_numpy_array<T>(data, count, batch);
}

template <typename T>
py::array to_numpy(nostd::Slice<T> source) {
    return to_numpy(source.data, source.size);
}

template <typename T>
py::array from_numpy(py::handle source, bool batch = true) {
    const auto empty = py::reinterpret_borrow<py::array>(py::handle{});
    if (!py::isinstance<py::array>(source)) return empty;
    auto array         = py::reinterpret_borrow<py::array>(source);
    constexpr int rank = MATH_RANK<T>;
    if (array.ndim() != rank + batch ||
        !array.dtype().equal(scalar_dtype<T>())) {
        return empty;
    }
    for (int i = 0; i < rank; ++i) {
        if (array.shape(i + batch) != MATH_EXTENT<T>) return empty;
    }
    if ((array.flags() & py::array::c_style) != 0) return array;
    return py::array::ensure(array, py::array::c_style);
}

template <typename T>
py::array snapshot_numpy(py::handle source) {
    const auto input = from_numpy<T>(source);
    if (!input)
        throw py::type_error(
            "Expected an ndarray with matching dtype and shape!");
    return copy_numpy_array<T>(input.data(),
                               static_cast<usize>(input.shape(0)));
}

// Only use on private, contiguous snapshots made by this binding.
template <typename T>
auto get_numpy_slice(const py::array& array) -> nostd::Slice<const T> {
    const auto count = static_cast<usize>(array.shape(0));
    if (count == 0) return {};
    return {static_cast<const T*>(array.data()), count};
}

inline void free_buffer(PyObject* capsule) noexcept {
    nostd::free(MIMALLOC_ALLOCATOR, PyCapsule_GetPointer(capsule, nullptr));
}

inline py::object own_buffer(void* data) {
    auto* capsule = PyCapsule_New(data, nullptr, free_buffer);
    if (capsule == nullptr) {
        nostd::free(MIMALLOC_ALLOCATOR, data);
        throw py::error_already_set{};
    }
    return py::reinterpret_steal<py::object>(capsule);
}

}

namespace pybind11::detail {

template <typename T>
    requires nostd::Is_Trivial_Value<nostd::Remove_Const_Type<T>>
struct type_caster<nostd::Slice<T>> {
    using Slice = nostd::Slice<T>;
    using Value = nostd::Remove_Const_Type<T>;
    PYBIND11_TYPE_CASTER(Slice, const_name("numpy.ndarray"));

    // Keep the copied storage alive for the bound call, including GIL release.
    object storage;

    bool load(handle source, bool) {
        const auto array = argus::python::from_numpy<Value>(source);
        if (!array) return false;
        const auto count = static_cast<usize>(array.shape(0));
        if (count == 0) {
            value   = {};
            storage = {};
            return true;
        }
        auto* data = nostd::allocate_array_uninitialized<Value>(
            argus::MIMALLOC_ALLOCATOR, count);
        if (data == nullptr) throw std::bad_alloc{};
        storage = argus::python::own_buffer(data);
        argus::python::copy_numpy(array.dtype(), data, array.data(), count,
                                  sizeof(Value));
        if constexpr (nostd::Is_Same<Value, argus::Hit>) {
            for (usize i = 0; i < count; ++i) {
                if (!data[i].hit) data[i] = {};
            }
        }
        value = {data, count};
        return true;
    }

    static handle cast(Slice source, return_value_policy, handle) {
        return argus::python::to_numpy(source).release();
    }
};

template <typename T>
    requires(argus::python::MATH_RANK<T> != 0)
struct type_caster<T> {
    PYBIND11_TYPE_CASTER(T, const_name("numpy.ndarray"));

    bool load(handle source, bool) {
        const auto array = argus::python::from_numpy<T>(source, false);
        if (!array) return false;
        argus::python::copy_numpy(array.dtype(), &value, array.data(), 1,
                                  sizeof(T));
        return true;
    }

    static handle cast(const T& source, return_value_policy, handle) {
        return argus::python::to_numpy(&source, 1, false).release();
    }
};

}
