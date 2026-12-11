#pragma once

#include <validation.hpp>

#include <argus/types.h>
#include <argus/allocator.hpp>
#include <argus/detail/nostd_types.hpp>
#include <argus/error.hpp>
#include <argus/lidar.hpp>
#include <argus/math.hpp>
#include <argus/mirror.hpp>
#include <argus/types.hpp>

#include <nostd/array.hpp>
#include <nostd/mem/allocator.hpp>
#include <nostd/mem/arena.hpp>
#include <nostd/slice.hpp>
#include <nostd/string_view.hpp>
#include <nostd/types.hpp>

namespace argus::binding {

inline Argus_Status status(Error error) noexcept {
    return static_cast<Argus_Status>(error);
}

inline Argus_Status invalid(const char* message) noexcept {
    return status(fail(Error::INVALID, nostd::String_View{message}));
}

inline Argus_Status out_of_memory() noexcept {
    return status(fail(Error::OUT_OF_MEMORY, "Binding allocation failed!"));
}

inline bool valid_span(const void* data, usize size) noexcept {
    return size == 0 || data != nullptr;
}

template <typename T>
bool allocate(nostd::Array<T>* out, usize count) noexcept {
    out->allocator = MIMALLOC_ALLOCATOR;
    if (!nostd::try_reserve(out, count)) return false;
    nostd::resize(out, count);
    return true;
}

template <typename T>
bool make_slice(nostd::Allocator allocator, usize count,
                nostd::Slice<T>* out) noexcept {
    auto* data =
        count == 0 ? nullptr : nostd::allocate_array<T>(allocator, count);
    if (count != 0 && data == nullptr) return false;
    for (usize i = 0; i < count; ++i) {
        data[i] = {};
    }
    *out = {data, count};
    return true;
}

template <typename T>
bool make_slice(nostd::Arena* arena, usize count,
                nostd::Slice<T>* out) noexcept {
    return make_slice(nostd::to_allocator(arena), count, out);
}

template <typename T>
T* allocate_record() noexcept {
    auto* out = nostd::allocate_array<T>(MIMALLOC_ALLOCATOR, 1);
    if (out != nullptr) *out = {};
    return out;
}

template <typename T>
void free_record(T* value) noexcept {
    nostd::free(MIMALLOC_ALLOCATOR, value);
}

inline Float3 from_c(Argus_Float3 v) noexcept {
    return {v.x, v.y, v.z};
}

inline Uint3 from_c(Argus_Uint3 v) noexcept {
    return {v.x, v.y, v.z};
}

inline Orientation from_c(Argus_Orientation v) noexcept {
    return {v.yaw, v.pitch, v.roll};
}

inline Float3x3 from_c(Argus_Rotation v) noexcept {
    return {{from_c(v.columns[0]), from_c(v.columns[1]), from_c(v.columns[2])}};
}

inline Mirror from_c(Argus_Mirror v) noexcept {
    return {from_c(v.position), from_c(v.orientation), {v.width, v.height}};
}

inline Ray from_c(Argus_Ray v) noexcept {
    return {from_c(v.origin), from_c(v.direction), v.max_distance};
}

inline Hit from_c(Argus_Hit v) noexcept {
    if (!v.hit) return {};
    return {from_c(v.position), from_c(v.normal), v.distance, v.facing,
            v.primitive,        v.mirror,         v.bounces,  true};
}

inline Argus_Float3 to_c(Float3 v) noexcept {
    return {v.x, v.y, v.z};
}

inline Argus_Uint3 to_c(Uint3 v) noexcept {
    return {v.x, v.y, v.z};
}

inline Argus_Orientation to_c(Orientation v) noexcept {
    return {v.yaw, v.pitch, v.roll};
}

inline Argus_Rotation to_c(Float3x3 v) noexcept {
    return {{to_c(v.columns[0]), to_c(v.columns[1]), to_c(v.columns[2])}};
}

inline Argus_Mirror to_c(Mirror v) noexcept {
    return {to_c(v.position), to_c(v.orientation), v.extent.width,
            v.extent.height};
}

inline Argus_Ray to_c(Ray v) noexcept {
    return {to_c(v.origin), to_c(v.direction), v.max_distance};
}

inline Argus_Hit to_c(Hit v) noexcept {
    if (!v.hit) return {};
    return {to_c(v.position), to_c(v.normal), v.distance, v.facing,
            v.primitive,      v.mirror,       v.bounces,  true};
}

template <typename Out, typename In>
Argus_Status copy_from_c(nostd::Array<Out>* out, const In* source,
                         usize count) noexcept {
    if (!valid_span(source, count)) return invalid("Missing input array!");
    if (!allocate(out, count)) return out_of_memory();
    for (usize index = 0; index < count; ++index) {
        out->data[index] = from_c(source[index]);
    }
    return ARGUS_OK;
}

template <typename Out, typename Range>
void copy_to_c(Out* out, const Range& source) noexcept {
    for (usize index = 0; index < source.size; ++index) {
        out[index] = to_c(source[index]);
    }
}

struct Lidar_Input {
    nostd::Array<Lidar> lidars;
    nostd::Array<Float3> directions;
};

inline void destroy(Lidar_Input* input) noexcept {
    nostd::destroy(&input->lidars);
    nostd::destroy(&input->directions);
}

inline Argus_Status count_rays(const Argus_Lidar* lidars, usize count,
                               usize* total) noexcept {
    if (total == nullptr || !valid_span(lidars, count)) {
        return invalid("Missing lidars or ray count!");
    }
    usize rays = 0;
    for (usize i = 0; i < count; ++i) {
        const auto& lidar = lidars[i];
        if (!valid_span(lidar.directions, lidar.direction_count) ||
            lidar.direction_count > nostd::USIZE_MAX - rays) {
            return invalid("Invalid LiDAR pattern size!");
        }
        rays += lidar.direction_count;
    }
    *total = rays;
    return ARGUS_OK;
}

inline Argus_Status copy_lidars(Lidar_Input* out, const Argus_Lidar* lidars,
                                usize count) noexcept {
    usize total       = 0;
    const auto result = count_rays(lidars, count, &total);
    if (result != ARGUS_OK) return result;
    if (!allocate(&out->lidars, count) || !allocate(&out->directions, total)) {
        return out_of_memory();
    }
    usize offset = 0;
    for (usize i = 0; i < count; ++i) {
        const auto& lidar      = lidars[i];
        auto* const directions = out->directions.data == nullptr
                                     ? nullptr
                                     : out->directions.data + offset;
        for (usize j = 0; j < lidar.direction_count; ++j) {
            const auto v = from_c(lidar.directions[j]);
            if (!binding::unit_direction(v))
                return invalid("LiDAR directions must be unit vectors!");
            directions[j] = v;
        }
        out->lidars[i] = {{{directions, lidar.direction_count}},
                          from_c(lidar.position),
                          from_c(lidar.orientation),
                          lidar.scale,
                          lidar.distance};
        offset += lidar.direction_count;
    }
    return ARGUS_OK;
}

inline Argus_Status copy_mesh(Mesh* out, Argus_Mesh_View mesh) noexcept {
    auto result = copy_from_c(&out->vertices, mesh.vertices, mesh.vertex_count);
    if (result != ARGUS_OK) return result;
    result = copy_from_c(&out->triangles, mesh.triangles, mesh.triangle_count);
    if (result != ARGUS_OK) return result;
    const auto* message = mesh_error(create_view(*out));
    return message == nullptr ? ARGUS_OK : invalid(message);
}

}
