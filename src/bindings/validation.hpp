#pragma once

#include <argus/math.hpp>
#include <argus/types.hpp>

#include <nostd/math.hpp>

namespace argus::binding {

inline bool finite(Float3 value) noexcept {
    return nostd::isfinite(value.x) && nostd::isfinite(value.y) &&
           nostd::isfinite(value.z);
}

inline bool unit_direction(Float3 value) noexcept {
    return nostd::abs(get_length_squared(value) - 1.0f) <= 1.0e-4f;
}

inline bool valid_ray(const Ray& ray) noexcept {
    return finite(ray.origin) && unit_direction(ray.direction) &&
           nostd::isfinite(ray.max_distance) && ray.max_distance >= 0.0f;
}

inline const char* mesh_error(const Mesh_View& mesh) noexcept {
    for (const auto& vertex : mesh.vertices) {
        if (!finite(vertex)) return "Mesh vertices must be finite!";
    }
    const auto count = mesh.vertices.size;
    for (const auto& triangle : mesh.triangles) {
        if (triangle.x >= count || triangle.y >= count || triangle.z >= count) {
            return "Mesh triangle index is out of range!";
        }
    }
    return nullptr;
}

}
