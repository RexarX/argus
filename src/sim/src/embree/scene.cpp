#include <argus/sim/embree/scene.hpp>

#include <argus/allocator.hpp>
#include <argus/detail/nostd_types.hpp>
#include <argus/error.hpp>
#include <argus/sim/embree/instance.hpp>
#include <argus/types.hpp>
#include <dispatch.hpp>

#include <embree4/rtcore.h>

#include <nostd/assert.hpp>
#include <nostd/mem/allocator.hpp>
#include <nostd/slice.hpp>
#include <nostd/types.hpp>

namespace argus::sim::embree {

extern const Backend_VTable TABLE;

namespace {

void release_geometry(RTCGeometry geometry, RTCScene rtc_scene) noexcept {
    if (geometry != nullptr) rtcReleaseGeometry(geometry);
    if (rtc_scene != nullptr) rtcReleaseScene(rtc_scene);
}

[[nodiscard]] bool indices_fit(const Mesh_View& mesh) noexcept {
    const usize vertices = mesh.vertices.size;
    if (vertices > nostd::U32_MAX) return false;
    if (mesh.triangles.size > nostd::U32_MAX) return false;
    const auto limit = static_cast<u32>(vertices);
    for (const Uint3& triangle : mesh.triangles) {
        if (triangle.x >= limit || triangle.y >= limit || triangle.z >= limit) {
            return false;
        }
    }
    return true;
}

auto commit(RTCDeviceTy* rtc, const Mesh_View& mesh) noexcept
    -> Result<RTCScene> {
    if (!indices_fit(mesh)) [[unlikely]] {
        return {.error = fail(
                    Error::INVALID,
                    "Mesh triangle references a vertex index out of range!")};
    }

    RTCScene rtc_scene = rtcNewScene(rtc);
    if (rtc_scene == nullptr) [[unlikely]] {
        return {.error = fail(Error::OUT_OF_MEMORY, "rtcNewScene failed!")};
    }
    rtcSetSceneBuildQuality(rtc_scene, RTC_BUILD_QUALITY_HIGH);

    const usize triangles = mesh.triangles.size;
    if (triangles > 0) [[likely]] {
        RTCGeometry geometry = rtcNewGeometry(rtc, RTC_GEOMETRY_TYPE_TRIANGLE);
        if (geometry == nullptr) [[unlikely]] {
            release_geometry(nullptr, rtc_scene);
            return {.error =
                        fail(Error::OUT_OF_MEMORY, "rtcNewGeometry failed!")};
        }
        rtcSetGeometryBuildQuality(geometry, RTC_BUILD_QUALITY_HIGH);

        const usize vertices = mesh.vertices.size;
        auto* vertex_dst     = static_cast<f32*>(rtcSetNewGeometryBuffer(
            geometry, RTC_BUFFER_TYPE_VERTEX, 0, RTC_FORMAT_FLOAT3,
            3 * sizeof(f32), vertices));
        auto* index_dst      = static_cast<u32*>(rtcSetNewGeometryBuffer(
            geometry, RTC_BUFFER_TYPE_INDEX, 0, RTC_FORMAT_UINT3,
            3 * sizeof(u32), triangles));
        if (vertex_dst == nullptr || index_dst == nullptr) [[unlikely]] {
            release_geometry(geometry, rtc_scene);
            return {.error = fail(Error::OUT_OF_MEMORY,
                                  "rtcSetNewGeometryBuffer failed!")};
        }

        f32* vertex = vertex_dst;
        for (const Float3& source : mesh.vertices) {
            vertex[0] = source.x;
            vertex[1] = source.y;
            vertex[2] = source.z;
            vertex += 3;
        }

        u32* index = index_dst;
        for (const Uint3& triangle : mesh.triangles) {
            index[0] = triangle.x;
            index[1] = triangle.y;
            index[2] = triangle.z;
            index += 3;
        }

        rtcCommitGeometry(geometry);
        if (rtcGetDeviceError(rtc) != RTC_ERROR_NONE) [[unlikely]] {
            release_geometry(geometry, rtc_scene);
            return {.error = fail(Error::INVALID, "rtcCommitGeometry failed!")};
        }

        rtcAttachGeometry(rtc_scene, geometry);
        rtcReleaseGeometry(geometry);
        if (rtcGetDeviceError(rtc) != RTC_ERROR_NONE) [[unlikely]] {
            release_geometry(nullptr, rtc_scene);
            return {.error = fail(Error::INVALID, "rtcAttachGeometry failed!")};
        }
    }

    rtcCommitScene(rtc_scene);
    if (rtcGetDeviceError(rtc) != RTC_ERROR_NONE) [[unlikely]] {
        release_geometry(nullptr, rtc_scene);
        return {.error = fail(Error::INVALID, "rtcCommitScene failed!")};
    }
    return {.value = rtc_scene};
}

}

auto create_scene(Instance* instance, const Mesh_View& mesh) noexcept
    -> Result<Scene*> {
    NOSTD_ASSERT(instance != nullptr);
    NOSTD_ASSERT(instance->rtc != nullptr);

    auto committed = commit(instance->rtc, mesh);
    if (!is_success(committed)) [[unlikely]] {
        return {.error = committed.error};
    }

    auto* scene = nostd::allocate_array<Scene>(get_default_allocator(), 1);
    if (scene == nullptr) [[unlikely]] {
        rtcReleaseScene(committed.value);
        return {.error = fail(Error::OUT_OF_MEMORY,
                              "Embree scene allocation failed!")};
    }

    scene->table     = &TABLE;
    scene->rtc_scene = committed.value;
    return {.value = scene};
}

void destroy(Scene* scene) noexcept {
    if (scene == nullptr) [[unlikely]] {
        return;
    }

    if (scene->rtc_scene != nullptr) [[likely]] {
        rtcReleaseScene(scene->rtc_scene);
        scene->rtc_scene = nullptr;
    }
    nostd::free(get_default_allocator(), scene);
}

auto trace(Scene* scene, nostd::Slice<const Ray> rays,
           nostd::Slice<Hit> hits) noexcept -> Result<void> {
    NOSTD_ASSERT(scene != nullptr);
    NOSTD_ASSERT(scene->rtc_scene != nullptr);
    NOSTD_ASSERT(rays.size == hits.size);

    RTCIntersectArguments args;
    rtcInitIntersectArguments(&args);
    args.flags = RTC_RAY_QUERY_FLAG_COHERENT;

    for (usize index = 0; index < rays.size; ++index) {
        Hit& hit = hits[index];
        hit      = {};

        const Ray& ray = rays[index];
        if (ray.max_distance <= 0.0F) continue;

        RTCRayHit query{};
        query.ray.org_x  = ray.origin.x;
        query.ray.org_y  = ray.origin.y;
        query.ray.org_z  = ray.origin.z;
        query.ray.tnear  = 0.0F;
        query.ray.dir_x  = ray.direction.x;
        query.ray.dir_y  = ray.direction.y;
        query.ray.dir_z  = ray.direction.z;
        query.ray.tfar   = ray.max_distance;
        query.ray.mask   = 0xFFFFFFFFU;
        query.hit.geomID = RTC_INVALID_GEOMETRY_ID;
        rtcIntersect1(scene->rtc_scene, &query, &args);
        if (query.hit.geomID == RTC_INVALID_GEOMETRY_ID) continue;

        hit.hit      = true;
        hit.distance = query.ray.tfar;
        hit.position = ray.origin + ray.direction * query.ray.tfar;
        const Float3 normal{query.hit.Ng_x, query.hit.Ng_y, query.hit.Ng_z};
        hit.normal    = normalize(normal);
        hit.primitive = query.hit.primID;
    }
    return {};
}

}
