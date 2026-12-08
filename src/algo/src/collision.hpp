#pragma once

#include <argus/detail/nostd_types.hpp>

#include <argus/allocator.hpp>
#include <argus/error.hpp>
#include <argus/math.hpp>
#include <argus/placement.hpp>

namespace argus {

struct Collision_Body {
    Collider collider;
    void* mesh = nullptr;
    nostd::Allocator allocator;
};

struct Mount_Contact {
    const Surface_Mount* mount = nullptr;
    Float3 normal;
    Float3 point;
    u32 face = 0;
};

auto prepare_collision(Collider collider) noexcept -> Result<Collision_Body>;
void destroy_collision(Collision_Body* body) noexcept;
auto intersects(const Collision_Body& a, Float3 position_a,
                const Float3x3& rotation_a, const Collision_Body& b,
                Float3 position_b, const Float3x3& rotation_b,
                const Mount_Contact* contact = nullptr) noexcept
    -> Result<bool>;

}
