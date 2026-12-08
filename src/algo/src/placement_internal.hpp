#pragma once

#include <argus/error.hpp>
#include <argus/placement.hpp>

#include <nostd/slice.hpp>

namespace argus {

auto validate_surface_mount(
    const Surface_Mount& mount,
    nostd::Slice<const Collision_Mesh> obstacles) noexcept -> Result<void>;

}
