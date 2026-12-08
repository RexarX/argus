#pragma once

#include <argus/detail/nostd_types.hpp>

#include <nostd/assert.hpp>
#include <nostd/math.hpp>

namespace argus {

template <typename T>
struct Vector3 {
    T x = {};
    T y = {};
    T z = {};
};

using Float3 = Vector3<f32>;
using Uint3  = Vector3<u32>;

static_assert(sizeof(Float3) == 3 * sizeof(f32), "Float3 must be packed.");
static_assert(sizeof(Uint3) == 3 * sizeof(u32), "Uint3 must be packed.");

struct Float3x3 {
    Float3 columns[3] = {};
};

struct Float4x4 {
    f32 columns[4][4] = {};
};

template <typename T>
[[nodiscard]] constexpr bool operator==(const Vector3<T>& a,
                                        const Vector3<T>& b) noexcept {
    return a.x == b.x && a.y == b.y && a.z == b.z;
}

[[nodiscard]] constexpr Float3 operator+(Float3 a, Float3 b) noexcept {
    return {.x = a.x + b.x, .y = a.y + b.y, .z = a.z + b.z};
}

[[nodiscard]] constexpr Float3 operator-(Float3 a, Float3 b) noexcept {
    return {.x = a.x - b.x, .y = a.y - b.y, .z = a.z - b.z};
}

[[nodiscard]] constexpr Float3 operator-(Float3 v) noexcept {
    return {.x = -v.x, .y = -v.y, .z = -v.z};
}

[[nodiscard]] constexpr Float3 operator*(Float3 v, f32 scale) noexcept {
    return {.x = v.x * scale, .y = v.y * scale, .z = v.z * scale};
}

[[nodiscard]] constexpr Float3 operator*(f32 scale, Float3 v) noexcept {
    return v * scale;
}

[[nodiscard]] constexpr Float3 operator/(Float3 v, f32 divisor) noexcept {
    return {.x = v.x / divisor, .y = v.y / divisor, .z = v.z / divisor};
}

[[nodiscard]] constexpr Float3 operator*(const Float3x3& matrix,
                                         Float3 v) noexcept {
    return matrix.columns[0] * v.x + matrix.columns[1] * v.y +
           matrix.columns[2] * v.z;
}

[[nodiscard]] constexpr f32 dot(Float3 a, Float3 b) noexcept {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

[[nodiscard]] constexpr Float3 cross_product(Float3 a, Float3 b) noexcept {
    return {.x = a.y * b.z - a.z * b.y,
            .y = a.z * b.x - a.x * b.z,
            .z = a.x * b.y - a.y * b.x};
}

[[nodiscard]] constexpr f32 get_length_squared(Float3 v) noexcept {
    return dot(v, v);
}

[[nodiscard]] inline f32 get_length(Float3 v) noexcept {
    return nostd::sqrt(get_length_squared(v));
}

[[nodiscard]] inline Float3 normalize(Float3 v) noexcept {
    const f32 length = get_length(v);
    return length > 0.0F ? v / length : v;
}

[[nodiscard]] constexpr Float4x4 create_identity_matrix() noexcept {
    return {{{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}}};
}

/// @brief Unit direction for yaw and pitch.
/// @details YAW rotates about world +Y and pitch rises toward +Y. YAW 0 and
/// pitch 0 points forward along +Z. This is the forward column of
/// `create_rotation_matrix` at roll 0. Angles are radians.
/// @param yaw Rotation about world +Y
/// @param pitch Rotation toward world +Y
/// @return Unit direction
[[nodiscard]] inline Float3 get_direction(f32 yaw, f32 pitch) noexcept {
    const f32 cosine_pitch = nostd::cos(pitch);
    return {.x = cosine_pitch * nostd::sin(yaw),
            .y = nostd::sin(pitch),
            .z = cosine_pitch * nostd::cos(yaw)};
}

/// @brief Scales the angle between `direction` and +Z.
/// @param direction Unit direction
/// @param scale Factor applied to that angle. `1` leaves `direction`
/// unchanged
/// @return Unit direction
[[nodiscard]] inline Float3 scale_angle(Float3 direction, f32 scale) noexcept {
    if (scale == 1.0F) return direction;

    const f32 off =
        nostd::sqrt(direction.x * direction.x + direction.y * direction.y);
    const f32 scaled = nostd::atan2(off, direction.z) * scale;
    const f32 along  = nostd::cos(scaled);
    const f32 across = nostd::sin(scaled);
    if (off <= 1.0e-8F) {
        return {.x = 0.0F, .y = 0.0F, .z = direction.z < 0.0F ? -along : along};
    }
    const f32 factor = across / off;
    return {.x = direction.x * factor, .y = direction.y * factor, .z = along};
}

/// @brief Creates an orthonormal frame for yaw, pitch, and roll.
/// @details Columns are right (+X), up (+Y), and forward (+Z) in world
/// space. YAW rotates about world +Y, pitch rises toward +Y, and roll
/// twists about forward. YAW 0 and pitch 0 points forward along +Z. ROLL 0
/// keeps up on world +Y when forward is +Z. Angles are radians.
/// @param yaw Rotation about world +Y
/// @param pitch Rotation toward world +Y
/// @param roll Twist about the forward axis
/// @return Frame whose columns are right, up, and forward
/// @note PITCH near ±π/2 is singular. The frame stays orthonormal, but yaw
/// and roll trade off. Keep pitch bounds inside that open range.
[[nodiscard]] inline Float3x3 create_rotation_matrix(f32 yaw, f32 pitch,
                                                     f32 roll) noexcept {
    const Float3 forward = get_direction(yaw, pitch);

    Float3 right  = cross_product({.x = 0, .y = 1, .z = 0}, forward);
    f32 length_sq = get_length_squared(right);
    if (length_sq <= 1.0e-8F) {
        right     = cross_product({.x = 0, .y = 0, .z = 1}, forward);
        length_sq = get_length_squared(right);
    }
    right            = right / nostd::sqrt(length_sq);
    const Float3 up0 = cross_product(forward, right);

    const f32 cosine_roll = nostd::cos(roll);
    const f32 sine_roll   = nostd::sin(roll);
    const Float3 up       = up0 * cosine_roll - right * sine_roll;
    right                 = right * cosine_roll + up0 * sine_roll;

    Float3x3 frame;
    frame.columns[0] = right;
    frame.columns[1] = up;
    frame.columns[2] = forward;
    return frame;
}

/// @brief Model matrix for one pose.
/// @param position Translation
/// @param yaw Rotation about world +Y, in radians
/// @param pitch Rotation toward world +Y, in radians
/// @param roll Twist about the forward axis, in radians
/// @param scale Per-axis scale
/// @return Column-major model matrix
[[nodiscard]] inline Float4x4 create_model_matrix(Float3 position, f32 yaw,
                                                  f32 pitch, f32 roll,
                                                  Float3 scale) noexcept {
    const Float3x3 rotation = create_rotation_matrix(yaw, pitch, roll);
    const Float3 right      = rotation.columns[0] * scale.x;
    const Float3 up         = rotation.columns[1] * scale.y;
    const Float3 forward    = rotation.columns[2] * scale.z;
    return {{{right.x, right.y, right.z, 0},
             {up.x, up.y, up.z, 0},
             {forward.x, forward.y, forward.z, 0},
             {position.x, position.y, position.z, 1}}};
}

/// @brief View matrix that looks from `eye` toward `target`.
/// @details The camera looks along -Z. `up` builds the right axis. The
/// matrix maps world space into camera space.
/// @param eye Camera position
/// @param target Point the camera looks at
/// @param up World up direction. Must not be parallel to the view
/// @return Column-major view matrix
/// @warning Asserts in next cases:
/// - If `eye` equals `target`.
/// - If `up` is parallel to the view direction.
[[nodiscard]] inline Float4x4 create_look_at_matrix(Float3 eye, Float3 target,
                                                    Float3 up) noexcept {
    const Float3 offset = eye - target;
    NOSTD_ASSERT(get_length_squared(offset) > 0.0F);
    const Float3 forward = normalize(offset);
    const Float3 crossed = cross_product(up, forward);
    NOSTD_ASSERT(get_length_squared(crossed) > 0.0F);
    const Float3 right  = normalize(crossed);
    const Float3 lifted = cross_product(forward, right);

    Float4x4 view      = create_identity_matrix();
    view.columns[0][0] = right.x;
    view.columns[1][0] = right.y;
    view.columns[2][0] = right.z;
    view.columns[0][1] = lifted.x;
    view.columns[1][1] = lifted.y;
    view.columns[2][1] = lifted.z;
    view.columns[0][2] = forward.x;
    view.columns[1][2] = forward.y;
    view.columns[2][2] = forward.z;
    view.columns[3][0] = -dot(right, eye);
    view.columns[3][1] = -dot(lifted, eye);
    view.columns[3][2] = -dot(forward, eye);
    return view;
}

/// @brief Perspective projection matrix.
/// @details `fov_y` is the vertical field of view in radians. Clip space
/// uses a negative forward axis, matching the gui camera.
/// @param fov_y Vertical field of view, in radians
/// @param aspect Width divided by height
/// @param near_plane Distance to the near clip plane
/// @param far_plane Distance to the far clip plane
/// @return Column-major projection matrix
/// @warning Asserts in next cases:
/// - If `fov_y` is not inside (0, pi).
/// - If `aspect` is not positive.
/// - If `near_plane` is not positive.
/// - If `far_plane` is not greater than `near_plane`.
[[nodiscard]] inline Float4x4 create_perspective_matrix(
    f32 fov_y, f32 aspect, f32 near_plane, f32 far_plane) noexcept {
    NOSTD_ASSERT(fov_y > 0.0F);
    NOSTD_ASSERT(fov_y < nostd::F32_PI);
    NOSTD_ASSERT(aspect > 0.0F);
    NOSTD_ASSERT(near_plane > 0.0F);
    NOSTD_ASSERT(far_plane > near_plane);

    const f32 focal          = 1.0F / nostd::tan(fov_y * 0.5F);
    Float4x4 projection      = {};
    projection.columns[0][0] = focal / aspect;
    projection.columns[1][1] = focal;
    projection.columns[2][2] =
        (far_plane + near_plane) / (near_plane - far_plane);
    projection.columns[2][3] = -1.0F;
    projection.columns[3][2] =
        (2.0F * far_plane * near_plane) / (near_plane - far_plane);
    return projection;
}

}
