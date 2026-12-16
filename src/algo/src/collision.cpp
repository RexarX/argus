#include "collision.hpp"

#include <argus/allocator.hpp>
#include <argus/detail/nostd_types.hpp>
#include <argus/error.hpp>
#include <argus/math.hpp>
#include <argus/placement.hpp>

#include <new>

#include <fcl/geometry/bvh/BVH_model.h>
#include <fcl/geometry/shape/box.h>
#include <fcl/geometry/shape/sphere.h>
#include <fcl/math/bv/OBB.h>
#include <fcl/math/bv/OBBRSS.h>
#include <fcl/narrowphase/collision.h>

#include <nostd/math.hpp>
#include <nostd/mem/allocator.hpp>
#include <nostd/sort.hpp>

namespace argus {

namespace {

using Model                        = fcl::BVHModel<fcl::OBBRSS<double>>;
using Vector                       = fcl::Vector3<double>;
using Transform                    = fcl::Transform3<double>;
constexpr double CONTACT_TOLERANCE = 1.0e-6;

Vector vector(Float3 v) noexcept {
    return {v.x, v.y, v.z};
}

Transform transform(Float3 position, const Float3x3& rotation) noexcept {
    auto result          = Transform::Identity();
    result.translation() = vector(position);
    for (int axis = 0; axis < 3; ++axis) {
        result.linear().col(axis) = vector(rotation.columns[axis]);
    }
    return result;
}

bool is_finite(Float3 v) noexcept {
    return nostd::isfinite(v.x) && nostd::isfinite(v.y) && nostd::isfinite(v.z);
}

bool valid_face(const Mesh_View& mesh, Uint3 face) noexcept {
    if (face.x >= mesh.vertices.size || face.y >= mesh.vertices.size ||
        face.z >= mesh.vertices.size) {
        return false;
    }
    const Vector ab =
        vector(mesh.vertices[face.y]) - vector(mesh.vertices[face.x]);
    const Vector ac =
        vector(mesh.vertices[face.z]) - vector(mesh.vertices[face.x]);
    return ab.cross(ac).squaredNorm() > 0.0;
}

auto validate_solid(const Mesh_View& mesh) noexcept -> Result<void> {
    struct Edge {
        u32 low      = 0;
        u32 high     = 0;
        bool forward = false;
    };
    const auto allocator = MIMALLOC_ALLOCATOR;
    const auto count     = mesh.triangles.size * 3;
    auto* edges          = nostd::allocate_array<Edge>(allocator, count);
    if (edges == nullptr) {
        return {.error = fail(Error::OUT_OF_MEMORY,
                              "Could not validate solid collider!")};
    }
    usize cursor = 0;
    for (const auto face : mesh.triangles) {
        const u32 indices[] = {face.x, face.y, face.z};
        for (usize side = 0; side < 3; ++side) {
            const auto a    = indices[side];
            const auto b    = indices[(side + 1) % 3];
            edges[cursor++] = {.low     = nostd::min(a, b),
                               .high    = nostd::max(a, b),
                               .forward = a < b};
        }
    }
    const auto same_edge = [](const Edge& a, const Edge& b) noexcept {
        return a.low == b.low && a.high == b.high;
    };
    nostd::sort(
        edges, count,
        [](const Edge& a, const Edge& b) noexcept {
            return a.low < b.low || (a.low == b.low && a.high < b.high);
        },
        allocator);
    bool closed = (count % 2 == 0);
    for (usize index = 0; closed && index + 1 < count; index += 2) {
        const auto& a = edges[index];
        const auto& b = edges[index + 1];
        closed        = same_edge(a, b) && a.forward != b.forward &&
                        (index + 2 == count || !same_edge(a, edges[index + 2]));
    }
    nostd::free(allocator, edges);
    if (!closed) {
        return {
            .error = fail(
                Error::INVALID,
                "Solid collider must have paired, oppositely wound edges!")};
    }
    return {};
}

bool add_triangle(Model* model, Float3 a, Float3 b, Float3 c) noexcept {
    return model->addTriangle(vector(a), vector(b), vector(c)) == fcl::BVH_OK;
}

bool inside(const Collision_Body& body, const Vector& p) noexcept {
    const auto& collider = body.collider;
    if (collider.kind == Collider_Kind::BOX) {
        return ((p - vector(collider.center)).cwiseAbs().array() <
                vector(collider.half_extent).array() - CONTACT_TOLERANCE)
            .all();
    }
    if (collider.kind == Collider_Kind::SPHERE) {
        return (p - vector(collider.center)).norm() <
               collider.radius - CONTACT_TOLERANCE;
    }
    if (!collider.geometry.solid) return false;

    const auto& bounds = static_cast<const Model*>(body.mesh)->aabb_local;
    if (!bounds.contain(p)) return false;
    const auto& mesh = collider.geometry.mesh;
    double angle     = 0.0;
    for (const auto triangle : mesh.triangles) {
        const Vector a      = vector(mesh.vertices[triangle.x]) - p;
        const Vector b      = vector(mesh.vertices[triangle.y]) - p;
        const Vector c      = vector(mesh.vertices[triangle.z]) - p;
        const Vector normal = (b - a).cross(c - a).normalized();
        if (nostd::abs(a.dot(normal)) <= CONTACT_TOLERANCE &&
            a.cross(b).dot(normal) >= 0.0 && b.cross(c).dot(normal) >= 0.0 &&
            c.cross(a).dot(normal) >= 0.0) {
            return false;
        }

        const double denominator = a.norm() * b.norm() * c.norm() +
                                   a.dot(b) * c.norm() + b.dot(c) * a.norm() +
                                   c.dot(a) * b.norm();
        angle += 2.0 * nostd::atan2(a.dot(b.cross(c)), denominator);
    }
    return nostd::abs(angle) > nostd::F64_TAU;
}

bool contains_mesh_vertex(const Model& model, int index,
                          const fcl::OBB<double>& query, const Mesh_View& mesh,
                          const Collision_Body& body,
                          const Transform& mesh_to_body) noexcept {
    const auto& node = model.getBV(index);
    if (!node.bv.obb.overlap(query)) return false;
    if (node.isLeaf()) {
        const auto face =
            mesh.triangles[static_cast<usize>(node.primitiveId())];
        return inside(body, mesh_to_body * vector(mesh.vertices[face.x])) ||
               inside(body, mesh_to_body * vector(mesh.vertices[face.y])) ||
               inside(body, mesh_to_body * vector(mesh.vertices[face.z]));
    }
    return contains_mesh_vertex(model, node.leftChild(), query, mesh, body,
                                mesh_to_body) ||
           contains_mesh_vertex(model, node.rightChild(), query, mesh, body,
                                mesh_to_body);
}

bool has_vertex_inside(const Collision_Body& a, const Collision_Body& b,
                       const Transform& a_to_b) noexcept {
    const auto& collider = a.collider;
    if (b.collider.kind != Collider_Kind::BOX &&
        b.collider.kind != Collider_Kind::SPHERE &&
        !b.collider.geometry.solid) {
        return false;
    }
    if (collider.kind == Collider_Kind::MESH) {
        auto center = vector(b.collider.center);
        auto extent = vector(b.collider.half_extent);
        if (b.collider.kind == Collider_Kind::SPHERE) {
            extent = Vector::Constant(b.collider.radius);
        } else if (b.collider.geometry.solid) {
            const auto& bounds = static_cast<const Model*>(b.mesh)->aabb_local;
            center             = (bounds.min_ + bounds.max_) * 0.5;
            extent             = (bounds.max_ - bounds.min_) * 0.5;
        }
        const Transform b_to_a = a_to_b.inverse();
        fcl::OBB<double> query;
        query.To     = b_to_a * center;
        query.axis   = b_to_a.linear();
        query.extent = extent + Vector::Constant(CONTACT_TOLERANCE);
        return contains_mesh_vertex(*static_cast<const Model*>(a.mesh), 0,
                                    query, collider.geometry.mesh, b, a_to_b);
    }
    if (inside(b, a_to_b * vector(collider.center))) return true;
    if (collider.kind != Collider_Kind::RECTANGLE) return false;
    for (const auto x : {-1.0F, 1.0F}) {
        for (const auto y : {-1.0F, 1.0F}) {
            const auto corner =
                collider.center + Float3{.x = x * collider.half_extent.x,
                                         .y = y * collider.half_extent.y,
                                         .z = 0.0f};
            if (inside(b, a_to_b * vector(corner))) return true;
        }
    }
    return false;
}

bool stays_above_mount(const Collision_Body& body, const Transform& pose,
                       const Mount_Contact& contact) noexcept {
    const auto& collider      = body.collider;
    const Vector normal       = vector(contact.normal);
    const Vector origin       = vector(contact.point);
    const Vector local_normal = pose.linear().transpose() * normal;
    if (collider.kind == Collider_Kind::MESH) {
        for (const auto vertex : collider.geometry.mesh.vertices) {
            if ((pose * vector(vertex) - origin).dot(normal) <
                -CONTACT_TOLERANCE) {
                return false;
            }
        }
        return true;
    }
    const double extent =
        collider.kind == Collider_Kind::SPHERE
            ? collider.radius
            : local_normal.cwiseAbs().dot(vector(collider.half_extent));
    return (pose * vector(collider.center) - origin).dot(normal) - extent >=
           -CONTACT_TOLERANCE;
}

bool is_mount_face(const Mesh_View& mesh, usize hit,
                   const Mount_Contact& contact) noexcept {
    if (hit == contact.face) return true;
    if (hit >= mesh.triangles.size) return false;
    bool designated = false;
    for (const auto index : contact.mount->faces) {
        if (index == hit) {
            designated = true;
            break;
        }
    }
    if (!designated) return false;
    const auto face     = mesh.triangles[hit];
    const Vector a      = vector(mesh.vertices[face.x]);
    const Vector b      = vector(mesh.vertices[face.y]);
    const Vector c      = vector(mesh.vertices[face.z]);
    const Vector normal = vector(contact.normal);
    const Vector origin = vector(contact.point);
    return (b - a).cross(c - a).normalized().dot(normal) > 1.0 - 1.0e-10 &&
           nostd::abs((a - origin).dot(normal)) <= CONTACT_TOLERANCE &&
           nostd::abs((b - origin).dot(normal)) <= CONTACT_TOLERANCE &&
           nostd::abs((c - origin).dot(normal)) <= CONTACT_TOLERANCE;
}

}

auto prepare_collision(Collider collider) noexcept -> Result<Collision_Body> {
    bool valid = is_finite(collider.center);
    switch (collider.kind) {
        using enum Collider_Kind;
        case BOX:
            valid = valid && is_finite(collider.half_extent) &&
                    collider.half_extent.x > 0 && collider.half_extent.y > 0 &&
                    collider.half_extent.z > 0;
            break;
        case SPHERE:
            valid = valid && nostd::isfinite(collider.radius) &&
                    collider.radius > 0;
            break;
        case RECTANGLE:
            valid = valid && is_finite(collider.half_extent) &&
                    collider.half_extent.x > 0 && collider.half_extent.y > 0;
            collider.half_extent.z = 0.0f;
            break;
        case MESH: {
            const auto& mesh = collider.geometry.mesh;
            valid =
                mesh.triangles.size != 0 &&
                mesh.triangles.size <= static_cast<usize>(nostd::S32_MAX / 3);
            for (const auto vertex : mesh.vertices) {
                valid = valid && is_finite(vertex);
            }
            for (const auto face : mesh.triangles) {
                valid = valid && valid_face(mesh, face);
            }
            break;
        }
        default:
            valid = false;
            break;
    }
    if (!valid) {
        return {.error = fail(Error::INVALID, "Invalid collision geometry!")};
    }
    if (collider.kind == Collider_Kind::MESH && collider.geometry.solid) {
        const auto solid = validate_solid(collider.geometry.mesh);
        if (!is_success(solid)) return {.error = solid.error};
    }

    if (collider.kind == Collider_Kind::BOX ||
        collider.kind == Collider_Kind::SPHERE) {
        return {.value = {.collider = collider}};
    }
    // Search slots may replace or destroy this model on a different thread.
    const auto allocator = MIMALLOC_ALLOCATOR;
    void* memory = nostd::allocate(allocator, sizeof(Model), alignof(Model));
    if (memory == nullptr) {
        return {.error =
                    fail(Error::OUT_OF_MEMORY, "Collider allocation failed!")};
    }
    auto* model      = new (memory) Model;
    const auto& mesh = collider.geometry.mesh;
    const int count  = collider.kind == Collider_Kind::RECTANGLE
                           ? 2
                           : static_cast<int>(mesh.triangles.size);
    bool built       = model->beginModel(count, 3 * count) == fcl::BVH_OK;
    if (collider.kind == Collider_Kind::RECTANGLE) {
        const auto c  = collider.center;
        const auto e  = collider.half_extent;
        const auto p0 = c + Float3{.x = -e.x, .y = -e.y, .z = 0};
        const auto p1 = c + Float3{.x = e.x, .y = -e.y, .z = 0};
        const auto p2 = c + Float3{.x = e.x, .y = e.y, .z = 0};
        const auto p3 = c + Float3{.x = -e.x, .y = e.y, .z = 0};
        built         = built && add_triangle(model, p0, p1, p2) &&
                        add_triangle(model, p0, p2, p3);
    } else {
        for (const auto face : mesh.triangles) {
            built = built &&
                    add_triangle(model, mesh.vertices[face.x],
                                 mesh.vertices[face.y], mesh.vertices[face.z]);
        }
    }
    if (!built || model->endModel() != fcl::BVH_OK) {
        model->~Model();
        nostd::free(allocator, model);
        return {.error = fail(Error::OUT_OF_MEMORY,
                              "Could not build collider BVH!")};
    }
    model->computeLocalAABB();
    return {
        .value = {.collider = collider, .mesh = model, .allocator = allocator}};
}

void destroy_collision(Collision_Body* body) noexcept {
    if (body->mesh != nullptr) {
        auto* model = static_cast<Model*>(body->mesh);
        model->~Model();
        nostd::free(body->allocator, model);
    }
    *body = {};
}

auto intersects(const Collision_Body& a, Float3 position_a,
                const Float3x3& rotation_a, const Collision_Body& b,
                Float3 position_b, const Float3x3& rotation_b,
                const Mount_Contact* contact) noexcept -> Result<bool> {
    const auto pose_a = transform(position_a, rotation_a);
    const auto pose_b = transform(position_b, rotation_b);
    auto shape_a      = pose_a;
    auto shape_b      = pose_b;
    const Vector ea   = vector(a.collider.half_extent) * 2.0;
    const Vector eb   = vector(b.collider.half_extent) * 2.0;
    const fcl::Box<double> box_a(ea), box_b(eb);
    const fcl::Sphere<double> sphere_a(a.collider.radius),
        sphere_b(b.collider.radius);
    const fcl::CollisionGeometry<double>* geo_a =
        static_cast<const Model*>(a.mesh);
    const fcl::CollisionGeometry<double>* geo_b =
        static_cast<const Model*>(b.mesh);
    if (geo_a == nullptr) {
        shape_a.translation() = pose_a * vector(a.collider.center);
        geo_a = a.collider.kind == Collider_Kind::BOX
                    ? static_cast<const fcl::CollisionGeometry<double>*>(&box_a)
                    : &sphere_a;
    }
    if (geo_b == nullptr) {
        shape_b.translation() = pose_b * vector(b.collider.center);
        geo_b = b.collider.kind == Collider_Kind::BOX
                    ? static_cast<const fcl::CollisionGeometry<double>*>(&box_b)
                    : &sphere_b;
    }

    const bool permit_contact =
        contact != nullptr && stays_above_mount(a, pose_a, *contact);
    fcl::CollisionRequest<double> request;
    if (permit_contact) {
        request.num_max_contacts = nostd::USIZE_MAX;
    }
    fcl::CollisionResult<double> result;
    fcl::collide(geo_a, shape_a, geo_b, shape_b, request, result);
    for (usize index = 0; index < result.numContacts(); ++index) {
        const auto& hit = result.getContact(index);
        if (!permit_contact) return {.value = true};
        const auto face = static_cast<usize>(hit.o1 == geo_b ? hit.b1 : hit.b2);
        if (!is_mount_face(b.collider.geometry.mesh, face, *contact)) {
            return {.value = true};
        }
    }

    return {.value = has_vertex_inside(a, b, pose_b.inverse() * pose_a) ||
                     has_vertex_inside(b, a, pose_a.inverse() * pose_b)};
}

}
