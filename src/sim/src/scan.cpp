#include <argus/sim/scan.hpp>

#include <argus/allocator.hpp>
#include <argus/detail/nostd_types.hpp>
#include <argus/error.hpp>
#include <argus/lidar.hpp>
#include <argus/math.hpp>
#include <argus/mirror.hpp>
#include <argus/sim/scene/scene.hpp>

#include <nostd/array.hpp>
#include <nostd/assert.hpp>
#include <nostd/math.hpp>
#include <nostd/slice.hpp>
#include <nostd/types.hpp>

namespace argus::sim {

namespace {

constexpr usize CHUNK       = 256;
constexpr f32 MIRROR_T_MIN  = 1.0e-4f;
constexpr f32 ORIGIN_OFFSET = 1.0e-3f;

struct Frame {
    Float3 position;
    Float3 tangent;
    Float3 bitangent;
    Float3 normal;
    f32 half_width  = 0.0f;
    f32 half_height = 0.0f;
    u16 mirror      = 0;
};

struct Mirror_Hit {
    f32 t       = 0.0f;
    u16 index   = 0;
    bool back   = false;
    bool exists = false;
};

struct Shot {
    Ray ray;
    f32 traveled  = 0.0f;
    u16 skip      = 0;
    u16 mirror    = 0;
    u8 bounces    = 0;
    bool has_skip = false;
    bool open     = false;
};

[[nodiscard]] f32 facing(Float3 direction, Float3 normal) noexcept {
    const f32 length_sq = get_length_squared(normal);
    if (length_sq <= 1.0e-12f) return 0.0F;
    normal = normal / nostd::sqrt(length_sq);
    if (dot(normal, direction) > 0.0F) normal = -normal;
    return dot(-direction, normal);
}

[[nodiscard]] Mirror_Hit nearest_mirror(const Ray& ray,
                                        nostd::Slice<const Frame> frames,
                                        u16 skip, bool has_skip,
                                        f32 limit) noexcept {
    Mirror_Hit hit;
    f32 best = limit;
    for (usize index = 0; index < frames.size; ++index) {
        if (has_skip && index == skip) continue;
        const Frame& frame = frames[index];
        if (frame.half_width <= 0.0f || frame.half_height <= 0.0f) continue;

        const f32 denom = dot(ray.direction, frame.normal);
        if (nostd::abs(denom) <= 1.0e-8f) continue;
        const f32 t = dot(frame.position - ray.origin, frame.normal) / denom;
        if (t <= MIRROR_T_MIN || t >= best) continue;

        const Float3 point    = ray.origin + ray.direction * t;
        const Float3 relative = point - frame.position;
        const f32 along       = dot(relative, frame.tangent);
        const f32 across      = dot(relative, frame.bitangent);
        if (nostd::abs(along) > frame.half_width ||
            nostd::abs(across) > frame.half_height) {
            continue;
        }

        best       = t;
        hit.t      = t;
        hit.index  = static_cast<u16>(index);
        hit.back   = denom > 0.0F;
        hit.exists = true;
    }
    return hit;
}

[[nodiscard]] bool reflect(Shot* shot, const Frame& frame, f32 t,
                           u16 index) noexcept {
    Float3 direction =
        shot->ray.direction -
        2.0F * dot(shot->ray.direction, frame.normal) * frame.normal;
    const f32 length_sq = get_length_squared(direction);
    if (length_sq <= 1.0e-12f) return false;
    direction = direction / nostd::sqrt(length_sq);
    if (t + ORIGIN_OFFSET >= shot->ray.max_distance) return false;

    const Float3 point  = shot->ray.origin + shot->ray.direction * t;
    shot->ray.origin    = point + direction * ORIGIN_OFFSET;
    shot->ray.direction = direction;
    shot->ray.max_distance -= t + ORIGIN_OFFSET;
    shot->traveled += t + ORIGIN_OFFSET;
    shot->bounces  = static_cast<u8>(shot->bounces + 1u);
    shot->skip     = index;
    shot->mirror   = frame.mirror;
    shot->has_skip = true;
    return true;
}

void write_scene(Hit* dst, const Hit& scene_hit, const Shot& shot) noexcept {
    if (!scene_hit.hit) {
        *dst = {};
        return;
    }

    *dst          = scene_hit;
    dst->distance = shot.traveled + scene_hit.distance;
    dst->bounces  = shot.bounces;
    dst->mirror   = shot.bounces == 0 ? u16{0} : shot.mirror;
    dst->facing   = facing(shot.ray.direction, scene_hit.normal);
}

[[nodiscard]] auto cast_lidar(Scene scene, const Lidar& lidar,
                              const Float3x3& pose,
                              nostd::Slice<const Frame> frames, u8 max_bounces,
                              nostd::Slice<Hit> hits) noexcept -> Result<void> {
    const usize count = lidar.pattern.directions.size;
    NOSTD_ASSERT(hits.size == count);
    if (count == 0) return {};

    for (usize base = 0; base < count; base += CHUNK) {
        const usize batch = nostd::min(CHUNK, count - base);
        Shot shots[CHUNK] = {};
        for (usize index = 0; index < batch; ++index) {
            const Float3& sample = lidar.pattern.directions[base + index];
            NOSTD_ASSERT(nostd::abs(get_length_squared(sample) - 1.0f) <=
                         1.0e-4f);
            Shot& shot            = shots[index];
            shot.ray.origin       = lidar.position;
            shot.ray.direction    = pose * scale_angle(sample, lidar.scale);
            shot.ray.max_distance = lidar.distance;
            shot.traveled         = 0.0f;
            shot.skip             = 0;
            shot.mirror           = 0;
            shot.bounces          = 0;
            shot.has_skip         = false;
            shot.open             = true;
        }

        while (true) {
            Ray rays[CHUNK]   = {};
            Hit traced[CHUNK] = {};
            usize slot[CHUNK] = {};
            usize active      = 0;
            for (usize index = 0; index < batch; ++index) {
                if (!shots[index].open) continue;
                slot[active] = index;
                rays[active] = shots[index].ray;
                ++active;
            }
            if (active == 0) break;

            const auto result = trace(scene, {.data = rays, .size = active},
                                      {.data = traced, .size = active});
            if (!is_success(result)) [[unlikely]] {
                return result;
            }

            bool pending = false;
            for (usize index = 0; index < active; ++index) {
                Shot& shot           = shots[slot[index]];
                Hit& dst             = hits[base + slot[index]];
                const Hit& scene_hit = traced[index];
                const f32 limit =
                    scene_hit.hit ? scene_hit.distance : shot.ray.max_distance;
                const auto mirror = nearest_mirror(shot.ray, frames, shot.skip,
                                                   shot.has_skip, limit);
                if (!mirror.exists) {
                    write_scene(&dst, scene_hit, shot);
                    shot.open = false;
                    continue;
                }
                if (mirror.back || shot.bounces >= max_bounces ||
                    !reflect(&shot, frames[mirror.index], mirror.t,
                             mirror.index)) {
                    dst       = {};
                    shot.open = false;
                    continue;
                }
                pending = true;
            }
            if (!pending) break;
        }
    }
    return {};
}

}

usize get_ray_count(nostd::Slice<const Lidar> lidars) noexcept {
    usize rays = 0;
    for (const Lidar& lidar : lidars) {
        const usize count = lidar.pattern.directions.size;
        NOSTD_ASSERT(rays <= nostd::USIZE_MAX - count);
        rays += count;
    }
    return rays;
}

auto cast(Scene scene, nostd::Slice<const Lidar> lidars,
          nostd::Slice<const Mirror> mirrors, u8 max_bounces,
          nostd::Slice<Hit> hits) noexcept -> Result<void> {
    return cast(scene, lidars, mirrors, max_bounces, hits, {}, {});
}

auto cast(Scene scene, nostd::Slice<const Lidar> lidars,
          nostd::Slice<const Mirror> mirrors, u8 max_bounces,
          nostd::Slice<Hit> hits, nostd::Slice<const Float3x3> lidar_rotations,
          nostd::Slice<const Float3x3> mirror_rotations) noexcept
    -> Result<void> {
    NOSTD_ASSERT(scene.ptr != nullptr);
    NOSTD_ASSERT(hits.size == get_ray_count(lidars));
    NOSTD_ASSERT(mirrors.size <= nostd::U16_MAX);
    NOSTD_ASSERT(lidar_rotations.size == 0 ||
                 lidar_rotations.size == lidars.size);
    NOSTD_ASSERT(mirror_rotations.size == 0 ||
                 mirror_rotations.size == mirrors.size);

    nostd::Array<Frame> frames{.allocator = get_default_allocator()};
    if (!nostd::try_reserve(&frames, mirrors.size)) {
        return {.error = fail(Error::OUT_OF_MEMORY,
                              "Could not allocate mirror frames!")};
    }
    for (usize index = 0; index < mirrors.size; ++index) {
        const Mirror& mirror = mirrors[index];
        const Float3x3 pose =
            mirror_rotations.size != 0
                ? mirror_rotations[index]
                : create_rotation_matrix(mirror.orientation.yaw,
                                         mirror.orientation.pitch,
                                         mirror.orientation.roll);
        Frame frame;
        frame.position    = mirror.position;
        frame.tangent     = pose.columns[0];
        frame.bitangent   = pose.columns[1];
        frame.normal      = pose.columns[2];
        frame.half_width  = mirror.extent.width * 0.5f;
        frame.half_height = mirror.extent.height * 0.5f;
        frame.mirror      = static_cast<u16>(index);
        nostd::append(&frames, frame);
    }

    usize offset = 0;
    for (usize index = 0; index < lidars.size; ++index) {
        const Lidar& lidar = lidars[index];
        const auto pose = lidar_rotations.size != 0
                              ? lidar_rotations[index]
                              : create_rotation_matrix(lidar.orientation.yaw,
                                                       lidar.orientation.pitch,
                                                       lidar.orientation.roll);
        const usize count = lidar.pattern.directions.size;
        const auto cast   = cast_lidar(scene, lidar, pose, frames, max_bounces,
                                       nostd::slice(hits, offset, count));
        if (!is_success(cast)) [[unlikely]] {
            nostd::destroy(&frames);
            return {.error = cast.error};
        }
        offset += count;
    }
    nostd::destroy(&frames);
    return {};
}

}
