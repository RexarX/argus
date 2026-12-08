#include <argus/coverage.hpp>

#include <argus/detail/nostd_types.hpp>

#include <argus/error.hpp>
#include <argus/lidar.hpp>
#include <argus/log.hpp>
#include <argus/math.hpp>
#include <argus/target.hpp>
#include <argus/types.hpp>
#include <argus/utils/array.hpp>
#include <argus/workspace.hpp>

#ifdef ARGUS_ENABLE_SIM
#include <argus/sim/scan.hpp>
#endif

#include <nostd/array.hpp>
#include <nostd/assert.hpp>
#include <nostd/math.hpp>
#include <nostd/slice.hpp>

namespace argus {

namespace {

constexpr f32 VOXEL_BIAS    = 1.0e-3f;
constexpr usize GROUP_LIMIT = 256;

struct Weighted {
    u32 id   = 0;
    f32 area = 0.0f;
};

[[nodiscard]] bool grid_fits(const Grid& grid) noexcept {
    const u64 dx = grid.dims.x;
    const u64 dy = grid.dims.y;
    const u64 dz = grid.dims.z;
    if (dy != 0 && dx > nostd::U64_MAX / dy) return false;

    const u64 xy = dx * dy;
    if (dz != 0 && xy > nostd::U64_MAX / dz) return false;

    return xy * dz <= nostd::U32_MAX;
}

[[nodiscard]] usize pattern_rays(nostd::Slice<const Lidar> lidars) noexcept {
    usize rays = 0;
    for (const Lidar& lidar : lidars) {
        const usize count = lidar.pattern.directions.size;
        NOSTD_ASSERT(rays <= nostd::USIZE_MAX - count);
        rays += count;
    }
    return rays;
}

[[nodiscard]] bool accepted(const Coverage& coverage, const Hit& hit) noexcept {
    if (!hit.hit) return false;
    if (coverage.accept == nullptr) return true;
    return coverage.accept(hit, coverage.accept_user);
}

[[nodiscard]] usize group_words(usize group_count) noexcept {
    if (group_count == 0) return 0;
    return (group_count + 63) / 64;
}

[[nodiscard]] const u32* find_target(nostd::Slice<const u32> targets,
                                     u32 id) noexcept {
    usize first = 0;
    usize last  = targets.size;
    while (first < last) {
        const usize middle = first + (last - first) / 2;
        if (targets[middle] < id) {
            first = middle + 1;
        } else {
            last = middle;
        }
    }
    return first < targets.size && targets[first] == id ? &targets[first]
                                                        : nullptr;
}

void run_combine(const Eval& eval, const Coverage& coverage,
                 nostd::Slice<f32> group_coverage) noexcept {
    const Combine combine =
        coverage.combine != nullptr ? coverage.combine : combine_union;
    combine(eval, coverage, eval.scratch, group_coverage);
}

}

Try_Get_Voxel_Id try_get_voxel_id(const Grid& grid, Float3 point,
                                  Float3 normal) noexcept {
    NOSTD_ASSERT(grid.voxel > 0.0f);

    const f32 length_sq = get_length_squared(normal);
    if (length_sq > 1.0e-12f) {
        point = point -
                normal * ((grid.voxel * VOXEL_BIAS) / nostd::sqrt(length_sq));
    }

    const f32 x = (point.x - grid.min.x) / grid.voxel;
    const f32 y = (point.y - grid.min.y) / grid.voxel;
    const f32 z = (point.z - grid.min.z) / grid.voxel;
    if (!nostd::isfinite(x) || !nostd::isfinite(y) || !nostd::isfinite(z)) {
        return {};
    }

    if (x < 0.0f || y < 0.0f || z < 0.0f) return {};

    if (x >= static_cast<f32>(grid.dims.x) ||
        y >= static_cast<f32>(grid.dims.y) ||
        z >= static_cast<f32>(grid.dims.z)) {
        return {};
    }

    const auto ix = static_cast<u32>(x);
    const auto iy = static_cast<u32>(y);
    const auto iz = static_cast<u32>(z);
    return {.id = (iz * grid.dims.y + iy) * grid.dims.x + ix, .exists = true};
}

namespace {

[[nodiscard]] Error collect_samples(const Mesh_View& mesh, const Grid& grid,
                                    nostd::Array<u32>* local,
                                    nostd::Array<Weighted>* samples) noexcept {
    const usize vertex_count = mesh.vertices.size;
    const f32 step           = grid.voxel * 0.5F;
    for (const Uint3& triangle : mesh.triangles) {
        if (triangle.x >= vertex_count || triangle.y >= vertex_count ||
            triangle.z >= vertex_count) [[unlikely]] {
            return fail(
                Error::INVALID,
                "Mesh triangle references a vertex index out of range!");
        }

        const Float3& v0   = mesh.vertices[triangle.x];
        const Float3 edge1 = mesh.vertices[triangle.y] - v0;
        const Float3 edge2 = mesh.vertices[triangle.z] - v0;
        const f32 length1  = get_length(edge1);
        const f32 length2  = get_length(edge2);
        if (!nostd::isfinite(length1) || !nostd::isfinite(length2))
            [[unlikely]] {
            return fail(Error::INVALID,
                        "Mesh triangle has non-finite edge length!");
        }

        const Float3 cross     = cross_product(edge1, edge2);
        const f32 cross_length = get_length(cross);
        if (!nostd::isfinite(cross_length)) [[unlikely]] {
            return fail(Error::INVALID,
                        "Mesh triangle has a non-finite normal!");
        }
        const f32 area = 0.5f * cross_length;

        const f32 count1 = nostd::ceil(length1 / step);
        const f32 count2 = nostd::ceil(length2 / step);
        if (count1 > 1.0e6f || count2 > 1.0e6f) [[unlikely]] {
            return fail(
                Error::INVALID,
                "Mesh triangle is too large for the coverage grid step!");
        }
        const s32 steps1 = count1 < 1.0f ? 1 : static_cast<s32>(count1);
        const s32 steps2 = count2 < 1.0f ? 1 : static_cast<s32>(count2);

        nostd::clear(local);
        for (s32 i = 0; i <= steps1; ++i) {
            const f32 a = static_cast<f32>(i) / static_cast<f32>(steps1);
            for (s32 j = 0; j <= steps2; ++j) {
                const f32 b = static_cast<f32>(j) / static_cast<f32>(steps2);
                if (a + b > 1.0F) continue;
                const Float3 point = v0 + edge1 * a + edge2 * b;
                const auto voxel   = try_get_voxel_id(grid, point, cross);
                if (voxel.exists && !try_append(local, voxel.id)) {
                    return fail(Error::OUT_OF_MEMORY,
                                "Could not allocate triangle samples!");
                }
            }
        }

        if (nostd::is_empty(*local)) continue;

        const f32 weight = area / static_cast<f32>(local->size);
        for (const u32 id : *local) {
            if (!try_append(samples, {.id = id, .area = weight})) {
                return fail(Error::OUT_OF_MEMORY,
                            "Could not allocate weighted samples!");
            }
        }
    }

    return Error::NONE;
}

}

auto surface_voxels(const Context& context, const Mesh_View& mesh,
                    const Grid& grid) noexcept -> Result<Surface> {
    if (!(grid.voxel > 0.0F) || !grid_fits(grid)) {
        return {
            .error = fail(
                Error::INVALID,
                "Coverage grid has invalid voxel size or too many voxels!")};
    }

    const auto allocator = nostd::is_valid(context.allocator)
                               ? context.allocator
                               : get_default_allocator();
    Surface surface      = create_surface_with(allocator);
    if (grid.dims.x == 0 || grid.dims.y == 0 || grid.dims.z == 0) {
        return {.value = surface};
    }

    const auto scratch_allocator = get_default_allocator();
    nostd::Array<u32> local{.allocator = scratch_allocator};
    nostd::Array<Weighted> samples{.allocator = scratch_allocator};
    const Error status = collect_samples(mesh, grid, &local, &samples);
    nostd::destroy(&local);
    if (status != Error::NONE) {
        nostd::destroy(&samples);
        return {.error = status};
    }

    nostd::sort(&samples,
                [](const Weighted& lhs, const Weighted& rhs) noexcept {
                    return lhs.id < rhs.id;
                });

    usize unique = 0;
    for (usize i = 0; i < samples.size; ++i) {
        if (i == 0 || samples[i - 1].id != samples[i].id) ++unique;
    }
    if (!nostd::try_reserve(&surface.voxels, unique) ||
        !nostd::try_reserve(&surface.area, unique)) {
        nostd::destroy(&samples);
        destroy(&surface);
        return {.error = fail(Error::OUT_OF_MEMORY,
                              "Could not allocate surface voxels!")};
    }
    for (const Weighted& sample : samples) {
        const auto* last = nostd::get_last(surface.voxels);
        if (last != nullptr && *last == sample.id) {
            *nostd::get_last(&surface.area) += sample.area;
        } else {
            nostd::append(&surface.voxels, sample.id);
            nostd::append(&surface.area, sample.area);
        }
    }
    nostd::destroy(&samples);
    return {.value = surface};
}

void combine_union(const Eval& eval, const Coverage& coverage,
                   nostd::Slice<u64> masks,
                   nostd::Slice<f32> group_coverage) noexcept {
    const usize group_count  = coverage.group_weights.size;
    const usize target_count = coverage.targets.size;
    NOSTD_ASSERT(group_count <= GROUP_LIMIT);
    NOSTD_ASSERT(coverage.groups.size == eval.lidars.size);
    NOSTD_ASSERT(group_coverage.size == group_count);
    NOSTD_ASSERT(masks.size == scratch_words(target_count, group_count));
    NOSTD_ASSERT(eval.hits.size == pattern_rays(eval.lidars));

    const usize words = group_words(group_count);
    nostd::fill(masks.data, u64{0}, masks.size);
    nostd::fill(group_coverage.data, 0.0f, group_coverage.size);
    if (target_count == 0 || group_count == 0) return;

    u32 counts[GROUP_LIMIT] = {};
    usize cursor            = 0;
    for (usize lidar_ordinal = 0; lidar_ordinal < eval.lidars.size;
         ++lidar_ordinal) {
        const Lidar& lidar = eval.lidars[lidar_ordinal];
        const u8 group     = coverage.groups[lidar_ordinal];
        NOSTD_ASSERT(static_cast<usize>(group) < group_count);
        const u64 bit     = u64{1} << (group % 64u);
        const usize word  = static_cast<usize>(group) / 64;
        const usize count = lidar.pattern.directions.size;
        for (usize sample = 0; sample < count; ++sample) {
            const Hit& hit = eval.hits[cursor++];
            if (!accepted(coverage, hit)) continue;
            const auto voxel =
                try_get_voxel_id(coverage.grid, hit.position, hit.normal);
            if (!voxel.exists) continue;
            const auto* found = find_target(coverage.targets, voxel.id);
            if (found == nullptr) continue;
            const auto target =
                static_cast<usize>(found - coverage.targets.data);
            u64& mask = masks[(target * words) + word];
            if ((mask & bit) != 0u) continue;
            mask |= bit;
            counts[group] += 1u;
        }
    }

    NOSTD_ASSERT(cursor == eval.hits.size);

    const f32 scale = 1.0f / static_cast<f32>(target_count);
    for (usize group = 0; group < group_count; ++group) {
        group_coverage[group] = static_cast<f32>(counts[group]) * scale;
    }
}

f32 score(nostd::Slice<const Term> terms, const Eval& eval) noexcept {
    f32 score = 0.0f;
    for (const Term& term : terms) {
        NOSTD_ASSERT(term.metric != nullptr);
        score += term.weight * term.metric(eval, term.user);
    }
    return score;
}

f32 coverage_metric(const Eval& eval, void* user) noexcept {
    NOSTD_ASSERT(user != nullptr);
    const auto& coverage    = *static_cast<const Coverage*>(user);
    const usize group_count = coverage.group_weights.size;
    NOSTD_ASSERT(group_count <= GROUP_LIMIT);

    f32 storage[GROUP_LIMIT] = {};
    const nostd::Slice<f32> fraction{storage, group_count};
    run_combine(eval, coverage, fraction);

    f32 score = 0.0F;
    for (usize group = 0; group < group_count; ++group) {
        score += coverage.group_weights[group] * fraction[group];
    }
    return score;
}

f32 blind_area_metric(const Eval& eval, void* user) noexcept {
    NOSTD_ASSERT(user != nullptr);
    const auto& coverage = *static_cast<const Coverage*>(user);
    NOSTD_ASSERT(coverage.area.size == coverage.targets.size);
    const usize group_count = coverage.group_weights.size;
    NOSTD_ASSERT(group_count <= GROUP_LIMIT);

    f32 storage[GROUP_LIMIT] = {};
    run_combine(eval, coverage, {.data = storage, .size = group_count});

    const usize words = group_words(group_count);
    f32 blind         = 0.0f;
    for (usize target = 0; target < coverage.targets.size; ++target) {
        bool covered = false;
        for (usize word = 0; word < words; ++word) {
            if (eval.scratch[(target * words) + word] != 0u) {
                covered = true;
                break;
            }
        }
        if (!covered) blind += coverage.area[target];
    }
    return blind;
}

f32 hit_density_cv_metric(const Eval& eval, void* user) noexcept {
    NOSTD_ASSERT(user != nullptr);
    const auto& coverage = *static_cast<const Coverage*>(user);
    NOSTD_ASSERT(eval.hits.size == pattern_rays(eval.lidars));
    const usize target_count = coverage.targets.size;
    if (target_count == 0) {
        return 0.0f;
    }

    const auto allocator = get_default_allocator();
    auto* data           = nostd::allocate_array<u32>(allocator, target_count);
    if (data == nullptr) {
        log::error("Could not allocate hit density counters!");
        return 0.0f;
    }
    const auto counts = nostd::create_slice(data, target_count);
    usize cursor      = 0;
    for (const Lidar& lidar : eval.lidars) {
        const usize count = lidar.pattern.directions.size;
        for (usize sample = 0; sample < count; ++sample) {
            const Hit& hit = eval.hits[cursor++];
            if (!accepted(coverage, hit)) continue;
            const auto voxel =
                try_get_voxel_id(coverage.grid, hit.position, hit.normal);
            if (!voxel.exists) continue;
            const auto* found = find_target(coverage.targets, voxel.id);
            if (found == nullptr) continue;
            const auto target =
                static_cast<usize>(found - coverage.targets.data);
            counts[target] += 1u;
        }
    }
    NOSTD_ASSERT(cursor == eval.hits.size);

    f64 sum       = 0.0;
    usize covered = 0;
    for (const u32 count : counts) {
        if (count == 0U) continue;
        sum += static_cast<f64>(count);
        ++covered;
    }

    if (covered == 0) {
        nostd::free(allocator, data);
        return 0.0F;
    }

    const f64 mean = sum / static_cast<f64>(covered);
    f64 variance   = 0.0;
    for (const u32 count : counts) {
        if (count == 0U) continue;
        const f64 delta = static_cast<f64>(count) - mean;
        variance += delta * delta;
    }
    nostd::free(allocator, data);
    variance /= static_cast<f64>(covered);
    if (mean == 0.0) return 0.0f;
    return static_cast<f32>(nostd::sqrt(variance) / mean);
}

f32 evaluate(nostd::Slice<const f32> params, Workspace* workspace) noexcept {
    NOSTD_ASSERT(workspace != nullptr);
    NOSTD_ASSERT(workspace->problem != nullptr);

    const Problem& problem = *workspace->problem;
    apply(problem.targets, workspace->lidars, workspace->mirrors, params);

#ifdef ARGUS_ENABLE_SIM
    const auto cast =
        sim::cast(problem.scene, workspace->lidars, workspace->mirrors,
                  problem.max_bounces, workspace->hits);
    if (!is_success(cast)) [[unlikely]] {
        return 0.0f;
    }
#endif

    Eval eval;
    eval.lidars  = workspace->lidars;
    eval.hits    = workspace->hits;
    eval.scratch = workspace->scratch;
    return score(problem.terms, eval);
}

}
