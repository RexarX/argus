#include <argus/placement.hpp>

#include "collision.hpp"
#include "placement_internal.hpp"

#include <argus/allocator.hpp>
#include <argus/coverage.hpp>
#include <argus/detail/search_pool.hpp>
#include <argus/sim/scan.hpp>
#include <argus/target.hpp>
#include <argus/utils/array.hpp>

#include <nostd/array.hpp>
#include <nostd/assert.hpp>
#include <nostd/checked.hpp>
#include <nostd/defer.hpp>
#include <nostd/math.hpp>

namespace argus {

namespace {

struct Device_State {
    const Placement_Device* definition = nullptr;
    Mount_Contact contact;
    Collision_Body body;
    Placement_Anchor anchor;
};

struct Placement_State {
    const Placement* placement = nullptr;
    nostd::Array<Device_State> devices;
    nostd::Array<Collision_Body> obstacles;
    nostd::Array<Float3x3> rotations;
    Placement_Report* report = nullptr;
    Error evaluation_error   = Error::NONE;
};

struct Placement_Lane {
    Placement_State state;
    Placement_Report report;
    nostd::Array<Lidar> lidars;
    nostd::Array<Mirror> mirrors;
    nostd::Array<Hit> hits;
    nostd::Array<u64> scratch;
};

struct Placement_Batch {
    const Search_Options* options;
    nostd::Slice<Workspace> workspaces;
    nostd::Slice<Placement_Lane> lanes;
    Placement_Report* report;
};

bool finite(Float3 v) noexcept {
    return nostd::isfinite(v.x) && nostd::isfinite(v.y) && nostd::isfinite(v.z);
}

bool valid(Bound bound) noexcept {
    return nostd::isfinite(bound.min) && nostd::isfinite(bound.max) &&
           bound.min <= bound.max;
}

bool within(Float3 position, const Surface_Mount& mount) noexcept {
    const f32 values[] = {position.x, position.y, position.z};
    for (usize axis = 0; axis < 3; ++axis) {
        const auto bound = mount.origin_bounds[axis];
        if (mount.limit_origin[axis] &&
            (values[axis] < bound.min || values[axis] > bound.max)) {
            return false;
        }
    }
    return true;
}

}

Result<void> validate_surface_mount(
    const Surface_Mount& mount,
    nostd::Slice<const Collision_Mesh> obstacles) noexcept {
    if (mount.obstacle >= obstacles.size || mount.faces.size == 0 ||
        !finite(mount.attachment) || !nostd::isfinite(mount.u) ||
        !nostd::isfinite(mount.v) || mount.u < 0 || mount.v < 0 ||
        mount.u + mount.v > 1) {
        return {.error = fail(Error::INVALID, "Invalid surface mount!")};
    }
    for (usize axis = 0; axis < 3; ++axis) {
        if (mount.limit_origin[axis] && !valid(mount.origin_bounds[axis])) {
            return {.error =
                        fail(Error::INVALID, "Invalid mounted origin bounds!")};
        }
    }
    const auto& mesh = obstacles[mount.obstacle].mesh;
    for (const auto index : mount.faces) {
        if (index >= mesh.triangles.size) {
            return {.error =
                        fail(Error::INVALID, "Mount face is out of range!")};
        }
        const auto face = mesh.triangles[index];
        if (face.x >= mesh.vertices.size || face.y >= mesh.vertices.size ||
            face.z >= mesh.vertices.size) {
            return {.error = fail(Error::INVALID,
                                  "Mount face has invalid vertices!")};
        }
        const auto a    = mesh.vertices[face.x];
        const auto b    = mesh.vertices[face.y];
        const auto c    = mesh.vertices[face.z];
        const auto area = get_length_squared(cross_product(b - a, c - a));
        if (!finite(a) || !finite(b) || !finite(c) || area <= 0 ||
            !nostd::isfinite(area)) {
            return {.error = fail(Error::INVALID, "Mount face is degenerate!")};
        }
    }
    return {};
}

namespace {

Collider fit_lidar(Collider collider) noexcept {
    if (collider.kind != Collider_Kind::AUTOMATIC) return collider;
    collider.kind       = Collider_Kind::BOX;
    const auto vertices = collider.geometry.mesh.vertices;
    if (vertices.size == 0) return collider;
    auto lo = vertices[0];
    auto hi = lo;
    for (const auto vertex : vertices) {
        if (!finite(vertex)) {
            collider.half_extent = {};
            return collider;
        }
        lo = {.x = nostd::min(lo.x, vertex.x),
              .y = nostd::min(lo.y, vertex.y),
              .z = nostd::min(lo.z, vertex.z)};
        hi = {.x = nostd::max(hi.x, vertex.x),
              .y = nostd::max(hi.y, vertex.y),
              .z = nostd::max(hi.z, vertex.z)};
    }
    collider.center      = lo * 0.5f + hi * 0.5f;
    collider.half_extent = hi * 0.5f - lo * 0.5f;
    return collider;
}

auto prepare(Placement_State* state, const Workspace& workspace,
             nostd::Slice<Bound> bounds) noexcept -> Result<void> {
    const auto& placement = *state->placement;
    const auto targets    = workspace.problem->targets;
    const auto valid_targets =
        validate(targets, workspace.lidars, workspace.mirrors);
    if (!is_success(valid_targets)) return valid_targets;
    const auto lidar_count = workspace.lidars.size;

    usize dimension = targets.size;
    for (const auto& device : placement.devices) {
        const bool lidar = device.subject == Subject::LIDAR;
        if ((!lidar && device.subject != Subject::MIRROR) ||
            device.index >= (lidar ? lidar_count : workspace.mirrors.size)) {
            return {.error = fail(Error::INVALID, "Invalid placement device!")};
        }
        auto& current =
            state->devices[device.index + (lidar ? 0 : lidar_count)];
        if (current.definition != nullptr) {
            return {.error =
                        fail(Error::INVALID, "Duplicate placement device!")};
        }
        current.definition = &device;
        if (device.mount == nullptr) continue;
        const auto result =
            validate_surface_mount(*device.mount, placement.obstacles);
        if (!is_success(result)) return result;
        if (!device.mount->sliding) continue;
        if (dimension > bounds.size || bounds.size - dimension < 3) {
            return {.error = fail(Error::INVALID,
                                  "Missing sliding mount parameters!")};
        }
        bounds[dimension++] = {.max =
                                   device.mount->faces.size > 1 ? 1.0f : 0.0f};
        bounds[dimension++] = {.max = 1.0f};
        bounds[dimension++] = {.max = 1.0f};
    }
    if (dimension != bounds.size) {
        return {.error = fail(Error::INVALID,
                              "Incorrect placement parameter count!")};
    }
    for (usize index = 0; index < targets.size; ++index) {
        const auto& target = targets[index];
        const auto offset  = target.subject == Subject::LIDAR ? 0 : lidar_count;
        const auto* device = state->devices[offset + target.index].definition;
        if (!target.bounded || (device != nullptr && device->mount != nullptr &&
                                (target.variable == Variable::X ||
                                 target.variable == Variable::Y ||
                                 target.variable == Variable::Z))) {
            return {.error = fail(Error::INVALID,
                                  "Invalid bounded target for placement!")};
        }
        if (target.variable == Variable::SCALE) {
            for (const auto direction :
                 workspace.lidars[target.index].pattern.directions) {
                const auto transverse = nostd::sqrt(direction.x * direction.x +
                                                    direction.y * direction.y);
                const auto polar      = nostd::atan2(transverse, direction.z);
                if (polar * target.max > nostd::F32_PI ||
                    (transverse <= 1.0e-8f && direction.z < 0.0f &&
                     (target.min != 1.0f || target.max != 1.0f))) {
                    return {.error = fail(Error::INVALID,
                                          "Scale bounds exceed the scan "
                                          "pattern's angular domain!")};
                }
            }
        }
        bounds[index] = {.min = target.min, .max = target.max};
    }

    if (!placement.check_collisions) return {};
    for (usize index = 0; index < placement.obstacles.size; ++index) {
        const auto result =
            prepare_collision({.kind     = Collider_Kind::MESH,
                               .geometry = placement.obstacles[index]});
        if (!is_success(result)) return {.error = result.error};
        state->obstacles[index] = result.value;
    }
    for (usize index = 0; index < state->devices.size; ++index) {
        auto& device  = state->devices[index];
        auto collider = device.definition != nullptr
                            ? device.definition->collider
                            : Collider{};
        if (index < lidar_count) {
            const bool automatic = collider.kind == Collider_Kind::AUTOMATIC;
            collider             = fit_lidar(collider);
            if (automatic &&
                (collider.half_extent.x <= 0 || collider.half_extent.y <= 0 ||
                 collider.half_extent.z <= 0)) {
                return {.error = fail(
                            Error::INVALID,
                            "LiDAR '%' needs housing geometry or a collider!",
                            index)};
            }
        }
        if (collider.kind == Collider_Kind::AUTOMATIC) continue;
        const auto result = prepare_collision(collider);
        if (!is_success(result)) return {.error = result.error};
        device.body = result.value;
    }
    return {};
}

Float3x3 rotation(Orientation orientation) noexcept {
    return create_rotation_matrix(orientation.yaw, orientation.pitch,
                                  orientation.roll);
}

bool valid_orientation(Orientation orientation) noexcept {
    return nostd::isfinite(orientation.yaw) &&
           nostd::isfinite(orientation.roll) &&
           orientation.pitch > -nostd::F32_HALF_PI &&
           orientation.pitch < nostd::F32_HALF_PI;
}

void resolve_mount(Device_State* device, const Collision_Mesh& obstacle,
                   nostd::Slice<const f32> parameters, bool lidar,
                   Float3* position, Float3x3* pose) noexcept {
    const auto& mount = *device->definition->mount;
    usize slot        = 0;
    auto u            = mount.u;
    auto v            = mount.v;
    if (mount.sliding) {
        slot = nostd::min(mount.faces.size - 1,
                          static_cast<usize>(static_cast<f64>(parameters[0]) *
                                             mount.faces.size));
        u    = parameters[1];
        v    = (1.0F - u) * parameters[2];
    }
    const auto index  = mount.faces[slot];
    const auto& mesh  = obstacle.mesh;
    const auto face   = mesh.triangles[index];
    const auto a      = mesh.vertices[face.x];
    const auto b      = mesh.vertices[face.y];
    const auto c      = mesh.vertices[face.z];
    const auto normal = normalize(cross_product(b - a, c - a));
    const auto anchor = a + (b - a) * u + (c - a) * v;
    if (mount.align) {
        auto tangent = lidar ? Float3{.x = 0, .y = 0, .z = 1}
                             : Float3{.x = 1, .y = 0, .z = 0};
        if (nostd::abs(dot(normal, tangent)) > 0.99f) {
            tangent = {.x = 0, .y = 1, .z = 0};
        }
        tangent = normalize(tangent - normal * dot(normal, tangent));
        const auto frame =
            lidar ? Float3x3{{cross_product(normal, tangent), normal, tangent}}
                  : Float3x3{{tangent, cross_product(normal, tangent), normal}};
        for (auto& axis : pose->columns) {
            axis = frame * axis;
        }
    }
    *position       = anchor - *pose * mount.attachment;
    device->anchor  = {.triangle = index, .u = u, .v = v, .mounted = true};
    device->contact = {
        .mount = &mount, .normal = normal, .point = anchor, .face = index};
}

auto evaluate_placement(nostd::Slice<const f32> params,
                        Workspace* workspace) noexcept
    -> Result<Candidate_Score> {
    auto& state  = *static_cast<Placement_State*>(workspace->user);
    auto* report = state.report;
    if (report != nullptr) ++report->evaluations;
    const auto reject =
        [report](Placement_Violation violation, usize device = 0,
                 usize other = 0) noexcept -> Result<Candidate_Score> {
        if (report != nullptr) {
            report->violation = violation;
            report->device    = device;
            report->other     = other;
            if (violation == Placement_Violation::OBSTACLE_COLLISION ||
                violation == Placement_Violation::DEVICE_COLLISION) {
                ++report->collision_rejections;
            }
        }
        return {};
    };

    const auto& placement  = *state.placement;
    const auto& problem    = *workspace->problem;
    const auto lidar_count = workspace->lidars.size;
    apply(problem.targets, workspace->lidars, workspace->mirrors,
          nostd::slice(params, 0, problem.targets.size));
    usize cursor = problem.targets.size;

    for (const auto& definition : placement.devices) {
        if (definition.mount == nullptr) continue;
        const bool lidar = definition.subject == Subject::LIDAR;
        const auto index = definition.index + (lidar ? 0 : lidar_count);
        auto& position = lidar ? workspace->lidars[definition.index].position
                               : workspace->mirrors[definition.index].position;
        const auto orientation =
            lidar ? workspace->lidars[definition.index].orientation
                  : workspace->mirrors[definition.index].orientation;
        if (!valid_orientation(orientation)) {
            return reject(Placement_Violation::DEVICE_PARAMETERS, index);
        }
        state.rotations[index] = rotation(orientation);
        const auto count = definition.mount->sliding ? usize{3} : usize{0};
        resolve_mount(&state.devices[index],
                      placement.obstacles[definition.mount->obstacle],
                      nostd::slice(params, cursor, count), lidar, &position,
                      &state.rotations[index]);
        cursor += count;
        if (!within(position, *definition.mount)) {
            return reject(Placement_Violation::MOUNT_ORIGIN, index);
        }
    }

    for (usize index = 0; index < state.devices.size; ++index) {
        const bool lidar       = index < lidar_count;
        const auto item        = lidar ? index : index - lidar_count;
        const auto orientation = lidar ? workspace->lidars[item].orientation
                                       : workspace->mirrors[item].orientation;
        if (!valid_orientation(orientation)) {
            return reject(Placement_Violation::DEVICE_PARAMETERS, index);
        }
        auto& device = state.devices[index];
        if (device.contact.mount == nullptr) {
            state.rotations[index] = rotation(orientation);
        }

        if (lidar) {
            const auto& value = workspace->lidars[item];
            if (!finite(value.position) || !nostd::isfinite(value.scale) ||
                value.scale <= 0 || !nostd::isfinite(value.distance) ||
                value.distance <= 0) {
                return reject(Placement_Violation::DEVICE_PARAMETERS, index);
            }
            continue;
        }

        const auto& value = workspace->mirrors[item];
        if (!finite(value.position) || !nostd::isfinite(value.extent.width) ||
            !nostd::isfinite(value.extent.height) || value.extent.width <= 0 ||
            value.extent.height <= 0) {
            return reject(Placement_Violation::DEVICE_PARAMETERS, index);
        }
        if (!placement.check_collisions ||
            (device.definition != nullptr &&
             device.definition->collider.kind != Collider_Kind::AUTOMATIC)) {
            continue;
        }
        const Float3 extent{.x = value.extent.width * 0.5F,
                            .y = value.extent.height * 0.5F,
                            .z = 0};
        if (device.body.mesh != nullptr &&
            device.body.collider.half_extent == extent) {
            continue;
        }
        const auto body = prepare_collision(
            {.kind = Collider_Kind::RECTANGLE, .half_extent = extent});
        if (!is_success(body)) return {.error = body.error};
        destroy_collision(&device.body);
        device.body = body.value;
    }

    const auto frames =
        nostd::create_slice(state.rotations.data, state.rotations.size);
    const Placement_Poses poses{
        .lidars          = workspace->lidars,
        .mirrors         = workspace->mirrors,
        .lidar_rotations = nostd::slice(frames, 0, lidar_count),
        .mirror_rotations =
            nostd::slice(frames, lidar_count, workspace->mirrors.size)};
    if (placement.constraint != nullptr) {
        const auto result = placement.constraint(poses, placement.user);
        if (!is_success(result)) return {.error = result.error};
        if (!result.value) return reject(Placement_Violation::CUSTOM_RULE);
    }

    if (placement.check_collisions) {
        const auto position = [lidar_count, &workspace](usize index) noexcept {
            return index < lidar_count
                       ? workspace->lidars[index].position
                       : workspace->mirrors[index - lidar_count].position;
        };
        const auto identity = rotation({});
        for (usize index = 0; index < state.devices.size; ++index) {
            const auto& device = state.devices[index];
            for (usize obstacle = 0; obstacle < state.obstacles.size;
                 ++obstacle) {
                const auto& contact = device.contact;
                const auto* allowed =
                    contact.mount != nullptr &&
                            contact.mount->obstacle == obstacle
                        ? &contact
                        : nullptr;
                const auto result = intersects(
                    device.body, position(index), frames[index],
                    state.obstacles[obstacle], {}, identity, allowed);
                if (!is_success(result)) return {.error = result.error};
                if (result.value) {
                    return reject(Placement_Violation::OBSTACLE_COLLISION,
                                  index, obstacle);
                }
            }
            for (usize other = 0; other < index; ++other) {
                const auto result = intersects(
                    device.body, position(index), frames[index],
                    state.devices[other].body, position(other), frames[other]);
                if (!is_success(result)) return {.error = result.error};
                if (result.value) {
                    return reject(Placement_Violation::DEVICE_COLLISION, index,
                                  other);
                }
            }
        }
    }

    const auto cast = sim::cast(problem.scene, poses.lidars, poses.mirrors,
                                problem.max_bounces, workspace->hits,
                                poses.lidar_rotations, poses.mirror_rotations);
    if (!is_success(cast)) {
        if (report != nullptr) report->trace_error = cast.error;
        return {.error = cast.error};
    }
    const Eval eval{.lidars  = poses.lidars,
                    .hits    = workspace->hits,
                    .scratch = workspace->scratch};
    const auto value = score(problem.terms, eval);
    if (!nostd::isfinite(value)) {
        return {.error =
                    fail(Error::INVALID, "Objective score must be finite!")};
    }
    if (report != nullptr) ++report->feasible;
    return {.value = {.value = value, .feasible = true}};
}

template <typename T>
void copy_values(nostd::Slice<const T> source,
                 nostd::Slice<T> destination) noexcept {
    for (usize index = 0; index < source.size; ++index) {
        destination[index] = source[index];
    }
}

auto score_placement(nostd::Slice<const f32> params,
                     Workspace* workspace) noexcept -> Result<Candidate_Score> {
    auto* state             = static_cast<Placement_State*>(workspace->user);
    const auto result       = evaluate_placement(params, workspace);
    state->evaluation_error = result.error;
    return result;
}

Error dispatch_placement(void* user, usize count, Search_Job job,
                         void* context) noexcept {
    const auto& batch = *static_cast<const Placement_Batch*>(user);
    auto* first       = static_cast<Placement_State*>(batch.workspaces[0].user);
    first->report     = nullptr;
    if (batch.report != nullptr) {
        for (usize index = 0; index < count; ++index) {
            batch.lanes[index].report = {};
            auto* state =
                static_cast<Placement_State*>(batch.workspaces[index].user);
            state->report = &batch.lanes[index].report;
        }
    }
    const auto error = batch.options->dispatch(batch.options->dispatch_user,
                                               count, job, context);
    first->report    = batch.report;
    if (batch.report != nullptr && error == Error::NONE) {
        for (usize index = 0; index < count; ++index) {
            const auto& report = batch.lanes[index].report;
            batch.report->evaluations += report.evaluations;
            batch.report->feasible += report.feasible;
            batch.report->collision_rejections += report.collision_rejections;
            if (report.violation != Placement_Violation::NONE) {
                batch.report->violation = report.violation;
                batch.report->device    = report.device;
                batch.report->other     = report.other;
            }
            if (report.trace_error != Error::NONE) {
                batch.report->trace_error = report.trace_error;
            }
            const auto* state = static_cast<const Placement_State*>(
                batch.workspaces[index].user);
            if (state->evaluation_error != Error::NONE) break;
        }
    }
    return error;
}

auto search_placement(nostd::Slice<const Bound> bounds, Workspace* working,
                      nostd::Slice<f32> candidate,
                      const Search_Options& options) noexcept -> Result<f32> {
    const auto count = detail::get_search_batch_width(options.concurrency,
                                                      options.evaluations);
    bool free        = false;
    for (const auto bound : bounds) {
        free |= bound.min < bound.max;
    }
    if (!free || count <= 1) {
        return optimize(bounds, score_placement,
                        nostd::create_slice(working, 1), candidate, options);
    }

    auto& first          = *static_cast<Placement_State*>(working->user);
    const auto allocator = MIMALLOC_ALLOCATOR;
    nostd::Array<Placement_Lane> lanes = {.allocator = allocator};
    nostd::Array<Workspace> workspaces = {.allocator = allocator};
    Result<f32> result;
    if (!try_resize(&lanes, count) || !try_resize(&workspaces, count)) {
        result.error =
            fail(Error::OUT_OF_MEMORY, "Could not allocate placement lanes!");
    } else {
        for (auto& lane : lanes) {
            lane = {};
        }
        workspaces[0] = *working;
        for (usize index = 1; index < count; ++index) {
            auto& lane                     = lanes[index];
            lane.state.placement           = first.placement;
            lane.state.obstacles           = first.obstacles;
            lane.state.devices.allocator   = allocator;
            lane.state.rotations.allocator = allocator;
            lane.lidars.allocator          = allocator;
            lane.mirrors.allocator         = allocator;
            lane.hits.allocator            = allocator;
            lane.scratch.allocator         = allocator;
            if (!try_resize(&lane.state.devices, first.devices.size)) {
                result.error = fail(Error::OUT_OF_MEMORY,
                                    "Could not allocate placement devices!");
                break;
            }
            copy_values<Device_State>(first.devices, lane.state.devices);
            if (!try_resize(&lane.state.rotations, first.rotations.size) ||
                !try_resize(&lane.lidars, working->lidars.size) ||
                !try_resize(&lane.mirrors, working->mirrors.size) ||
                !try_resize(&lane.hits, working->hits.size) ||
                !try_resize(&lane.scratch, working->scratch.size)) {
                result.error =
                    fail(Error::OUT_OF_MEMORY,
                         "Could not allocate placement lane buffers!");
                break;
            }
            copy_values<Lidar>(working->lidars, lane.lidars);
            copy_values<Mirror>(working->mirrors, lane.mirrors);
            workspaces[index] = {.problem = working->problem,
                                 .lidars  = lane.lidars,
                                 .mirrors = lane.mirrors,
                                 .hits    = lane.hits,
                                 .scratch = lane.scratch,
                                 .user    = &lane.state};
        }
        if (is_success(result)) {
            detail::Search_Pool pool;
            defer {
                detail::destroy(&pool);
            };
            auto dispatch_options = options;
            detail::use_search_pool(&dispatch_options, &pool, count);
            Placement_Batch batch = {.options    = &dispatch_options,
                                     .workspaces = workspaces,
                                     .lanes      = lanes,
                                     .report     = first.report};
            auto search           = options;
            search.dispatch       = dispatch_placement;
            search.dispatch_user  = &batch;
            result = optimize(bounds, score_placement, workspaces, candidate,
                              search);
        }
        for (usize index = 1; index < count; ++index) {
            auto& lane = lanes[index];
            for (usize device = 0; device < lane.state.devices.size; ++device) {
                auto& body = lane.state.devices[device].body;
                // Only an automatic mirror can replace its prepared collider.
                if (body.mesh != first.devices[device].body.mesh) {
                    destroy_collision(&body);
                }
            }
            nostd::destroy(&lane.scratch);
            nostd::destroy(&lane.hits);
            nostd::destroy(&lane.mirrors);
            nostd::destroy(&lane.lidars);
            nostd::destroy(&lane.state.rotations);
            nostd::destroy(&lane.state.devices);
        }
    }
    nostd::destroy(&workspaces);
    nostd::destroy(&lanes);
    return result;
}

auto run_placement(const Placement& placement, Workspace* workspace,
                   nostd::Slice<f32> params,
                   nostd::Slice<Float3x3> lidar_rotations,
                   nostd::Slice<Float3x3> mirror_rotations,
                   const Search_Options& options, Placement_Report* report,
                   bool preview,
                   nostd::Slice<Placement_Anchor> anchors = {}) noexcept
    -> Result<Candidate_Score> {
    NOSTD_ASSERT(workspace != nullptr);
    if (report != nullptr) *report = {};

    usize device_count = 0;
    if (workspace->problem == nullptr ||
        !sim::is_valid(workspace->problem->scene) ||
        workspace->problem->targets.size > params.size ||
        workspace->hits.size != sim::get_ray_count(workspace->lidars) ||
        workspace->mirrors.size > nostd::U16_MAX ||
        lidar_rotations.size != workspace->lidars.size ||
        mirror_rotations.size != workspace->mirrors.size ||
        !nostd::try_add(&device_count, workspace->lidars.size,
                        workspace->mirrors.size)) {
        return {.error = fail(Error::INVALID, "Invalid placement workspace!")};
    }
    const auto allocator         = MIMALLOC_ALLOCATOR;
    Placement_State state        = {.placement = &placement,
                                    .devices   = {.allocator = allocator},
                                    .obstacles = {.allocator = allocator},
                                    .rotations = {.allocator = allocator},
                                    .report    = report};
    nostd::Array<Lidar> lidars   = {.allocator = allocator};
    nostd::Array<Mirror> mirrors = {.allocator = allocator};
    nostd::Array<Bound> bounds   = {.allocator = allocator};
    nostd::Array<f32> candidate  = {.allocator = allocator};
    nostd::Array<usize> bins     = {.allocator = allocator};
    Result<Candidate_Score> result;
    if (!try_resize(&state.devices, device_count) ||
        !try_resize(&state.obstacles, placement.check_collisions
                                          ? placement.obstacles.size
                                          : 0) ||
        !try_resize(&state.rotations, device_count) ||
        !try_resize(&lidars, workspace->lidars.size) ||
        !try_resize(&mirrors, workspace->mirrors.size) ||
        !try_resize(&bounds, params.size) ||
        !try_resize(&candidate, params.size)) {
        result.error = fail(Error::OUT_OF_MEMORY,
                            "Could not allocate placement workspace!");
    } else {
        for (auto& device : state.devices) {
            device = {};
        }
        for (auto& obstacle : state.obstacles) {
            obstacle = {};
        }
        auto working    = *workspace;
        working.user    = &state;
        working.lidars  = lidars;
        working.mirrors = mirrors;
        copy_values<Lidar>(workspace->lidars, lidars);
        copy_values<Mirror>(workspace->mirrors, mirrors);
        copy_values<f32>(params, candidate);
        result.error = prepare(&state, working, bounds).error;
        if (is_success(result)) {
            auto search = options;
            const bool refine =
                options.method == Search_Method::HYBRID ||
                options.method == Search_Method::ADAPTIVE_HYBRID;
            if (refine && !try_resize(&bins, params.size)) {
                result.error = fail(Error::OUT_OF_MEMORY,
                                    "Could not allocate mount bins!");
            } else if (refine) {
                for (auto& bin : bins) {
                    bin = 0;
                }
                usize offset = workspace->problem->targets.size;
                for (const auto& device : placement.devices) {
                    if (device.mount == nullptr || !device.mount->sliding) {
                        continue;
                    }
                    bins[offset] = device.mount->faces.size;
                    offset += 3;
                }
                search.bins = bins;
            }
            if (is_success(result) && preview) {
                for (usize index = 0; index < bounds.size; ++index) {
                    if (!nostd::isfinite(candidate[index]) ||
                        candidate[index] < bounds[index].min ||
                        candidate[index] > bounds[index].max) {
                        result.error =
                            fail(Error::INVALID,
                                 "Initial value outside bounds at %!", index);
                        break;
                    }
                }
                if (is_success(result)) {
                    result = evaluate_placement(candidate, &working);
                }
            } else if (is_success(result)) {
                const auto best =
                    search_placement(bounds, &working, candidate, search);
                result = {.value = {.value    = best.value,
                                    .feasible = is_success(best)},
                          .error = best.error};
            }
        }
        bool multiple_candidates = false;
        if (!preview && is_success(result) && options.evaluations > 1) {
            for (const auto bound : bounds) {
                multiple_candidates |= bound.min < bound.max;
            }
        }
        if (is_success(result) && multiple_candidates) {
            state.report      = nullptr;
            const auto winner = evaluate_placement(candidate, &working);
            if (report != nullptr && is_success(winner) &&
                winner.value.feasible) {
                ++report->verification_scans;
            }
            if (!is_success(winner)) {
                result.error = winner.error;
            } else if (!winner.value.feasible ||
                       winner.value.value != result.value.value) {
                result.error = fail(Error::INVALID,
                                    "Winning placement did not reproduce!");
            }
        }
        if (is_success(result) && result.value.feasible) {
            copy_values<f32>(candidate, params);
            copy_values<Lidar>(lidars, workspace->lidars);
            copy_values<Mirror>(mirrors, workspace->mirrors);
            const auto frames =
                nostd::create_slice(state.rotations.data, device_count);
            nostd::copy(lidar_rotations, nostd::slice(frames, 0, lidars.size));
            nostd::copy(mirror_rotations,
                        nostd::slice(frames, lidars.size, mirrors.size));
            for (usize index = 0; index < anchors.size; ++index) {
                const auto& device = placement.devices[index];
                const auto offset =
                    device.subject == Subject::LIDAR ? 0 : lidars.size;
                anchors[index] = state.devices[offset + device.index].anchor;
            }
        }
        for (auto& device : state.devices) {
            destroy_collision(&device.body);
        }
        for (auto& obstacle : state.obstacles) {
            destroy_collision(&obstacle);
        }
    }
    nostd::destroy(&bins);
    nostd::destroy(&candidate);
    nostd::destroy(&bounds);
    nostd::destroy(&mirrors);
    nostd::destroy(&lidars);
    nostd::destroy(&state.rotations);
    nostd::destroy(&state.obstacles);
    nostd::destroy(&state.devices);
    return result;
}

auto run_setup(const Placement_Setup& setup, Workspace* workspace,
               nostd::Slice<Float3x3> lidar_rotations,
               nostd::Slice<Float3x3> mirror_rotations,
               const Search_Options& options, Placement_Report* report,
               bool preview,
               nostd::Slice<Placement_Anchor> anchors = {}) noexcept
    -> Result<Candidate_Score> {
    NOSTD_ASSERT(workspace != nullptr);
    if (report != nullptr) *report = {};
    if (workspace->problem == nullptr) {
        return {.error = fail(Error::INVALID, "Missing placement problem!")};
    }

    const auto allocator                   = MIMALLOC_ALLOCATOR;
    nostd::Array<Placement_Device> devices = {.allocator = allocator};
    nostd::Array<Surface_Mount> mounts     = {.allocator = allocator};
    nostd::Array<Target> targets           = {.allocator = allocator};
    nostd::Array<f32> params               = {.allocator = allocator};
    Result<Candidate_Score> result;
    usize sliding = 0;
    if (!try_resize(&devices, setup.settings.size) ||
        !try_resize(&mounts, setup.settings.size)) {
        result.error = fail(Error::OUT_OF_MEMORY,
                            "Could not allocate placement settings!");
    }

    for (usize index = 0; index < setup.settings.size && is_success(result);
         ++index) {
        const auto& settings = setup.settings[index];
        auto& device         = devices[index];
        device               = settings.device;
        if (device.mount != nullptr) {
            mounts[index] = *device.mount;
            device.mount  = &mounts[index];
            if (device.mount->sliding) {
                if (settings.initial_face >= device.mount->faces.size ||
                    !nostd::try_add(&sliding, sliding, usize{3})) {
                    result.error =
                        fail(Error::INVALID,
                             "Invalid initial sliding face at %!", index);
                    break;
                }
            }
        }

        bool seen[10] = {};
        for (const auto limit : settings.limits) {
            const auto field = static_cast<usize>(limit.variable);
            if (field >= 10 || seen[field] || !valid(limit.bound)) {
                result.error =
                    fail(Error::INVALID,
                         "Invalid or duplicate limit at device %!", index);
                break;
            }

            seen[field] = true;
            if (device.mount != nullptr && field < 3) {
                mounts[index].origin_bounds[field] = limit.bound;
                mounts[index].limit_origin[field]  = true;
            } else if (!try_append(&targets, {.min      = limit.bound.min,
                                              .max      = limit.bound.max,
                                              .index    = device.index,
                                              .subject  = device.subject,
                                              .variable = limit.variable,
                                              .bounded  = true})) {
                result.error = fail(Error::OUT_OF_MEMORY,
                                    "Could not allocate placement limits!");
                break;
            }
        }
    }

    usize count = 0;
    if (is_success(result) && (!nostd::try_add(&count, targets.size, sliding) ||
                               !try_resize(&params, count))) {
        result.error = fail(Error::OUT_OF_MEMORY,
                            "Could not allocate placement parameters!");
    }
    if (is_success(result)) {
        result.error =
            validate(targets, workspace->lidars, workspace->mirrors).error;
    }
    if (is_success(result)) {
        read(targets, workspace->lidars, workspace->mirrors,
             nostd::create_slice(params.data, targets.size));
        for (usize index = 0; index < targets.size; ++index) {
            if (targets[index].min == targets[index].max) {
                params[index] = targets[index].min;
            }
        }

        usize cursor = targets.size;
        for (const auto& settings : setup.settings) {
            const auto* mount = settings.device.mount;
            if (mount == nullptr || !mount->sliding) continue;
            const auto face_count = static_cast<f64>(mount->faces.size);
            params[cursor++] =
                mount->faces.size == 1
                    ? 0.0f
                    : static_cast<f32>(
                          (static_cast<f64>(settings.initial_face) + 0.5) /
                          face_count);
            params[cursor++] = mount->u;
            params[cursor++] =
                mount->u == 1.0f ? 0.0f : mount->v / (1.0f - mount->u);
        }

        auto problem              = *workspace->problem;
        problem.targets           = targets;
        auto work                 = *workspace;
        work.problem              = &problem;
        const Placement placement = {
            .devices          = devices,
            .obstacles        = setup.obstacles,
            .constraint       = setup.constraint,
            .user             = setup.user,
            .check_collisions = setup.check_collisions};
        result =
            run_placement(placement, &work, params, lidar_rotations,
                          mirror_rotations, options, report, preview, anchors);
    }
    nostd::destroy(&params);
    nostd::destroy(&targets);
    nostd::destroy(&mounts);
    nostd::destroy(&devices);
    return result;
}

}

auto optimize_placement(const Placement& placement, Workspace* workspace,
                        nostd::Slice<f32> params,
                        nostd::Slice<Float3x3> lidar_rotations,
                        nostd::Slice<Float3x3> mirror_rotations,
                        const Search_Options& options) noexcept -> Result<f32> {
    const auto result =
        run_placement(placement, workspace, params, lidar_rotations,
                      mirror_rotations, options, nullptr, false);
    return {.value = result.value.value, .error = result.error};
}

auto preview_placement(const Placement_Setup& setup, Workspace* workspace,
                       nostd::Slice<Float3x3> lidar_rotations,
                       nostd::Slice<Float3x3> mirror_rotations,
                       Placement_Report* report) noexcept
    -> Result<Candidate_Score> {
    return run_setup(setup, workspace, lidar_rotations, mirror_rotations, {},
                     report, true);
}

auto optimize_placement(const Placement_Setup& setup, Workspace* workspace,
                        nostd::Slice<Float3x3> lidar_rotations,
                        nostd::Slice<Float3x3> mirror_rotations,
                        const Search_Options& options,
                        Placement_Report* report) noexcept -> Result<f32> {
    const auto result = run_setup(setup, workspace, lidar_rotations,
                                  mirror_rotations, options, report, false);
    return {.value = result.value.value, .error = result.error};
}

auto optimize_placement(const Placement_Setup& setup, Workspace* workspace,
                        nostd::Slice<Float3x3> lidar_rotations,
                        nostd::Slice<Float3x3> mirror_rotations,
                        const Search_Options& options, Placement_Report* report,
                        nostd::Slice<Placement_Anchor> anchors) noexcept
    -> Result<f32> {
    if (anchors.size != setup.settings.size) {
        return {.error = fail(Error::INVALID, "Wrong placement anchor count!")};
    }
    const auto result =
        run_setup(setup, workspace, lidar_rotations, mirror_rotations, options,
                  report, false, anchors);
    return {.value = result.value.value, .error = result.error};
}

}
