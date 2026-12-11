#ifndef ARGUS_TYPES_H
#define ARGUS_TYPES_H

#include <argus/platform.h>

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define ARGUS_BINDINGS_API ARGUS_API

ARGUS_C_BEGIN

/// @brief Status returned by a binding operation.
typedef uint8_t Argus_Status;
enum { ARGUS_OK, ARGUS_UNSUPPORTED, ARGUS_OUT_OF_MEMORY, ARGUS_INVALID };

/// @brief Returns a diagnostic for the last failure on the calling thread.
ARGUS_BINDINGS_API const char* argus_last_error_message(void) ARGUS_C_NOEXCEPT;

/// @brief Three Cartesian coordinates.
typedef struct Argus_Float3 {
    float x, y, z;
} Argus_Float3;

/// @brief Three unsigned indices or dimensions.
typedef struct Argus_Uint3 {
    uint32_t x, y, z;
} Argus_Uint3;

/// @brief Right, up, and forward columns of a world rotation.
typedef struct Argus_Rotation {
    Argus_Float3 columns[3];
} Argus_Rotation;

/// @brief Yaw, pitch, and roll, in radians. Zero points along +Z.
typedef struct Argus_Orientation {
    float yaw, pitch, roll;
} Argus_Orientation;

/// @brief Read-only indexed mesh. Nonempty arrays require valid pointers.
typedef struct Argus_Mesh_View {
    const Argus_Float3* vertices;
    size_t vertex_count;
    const Argus_Uint3* triangles;
    size_t triangle_count;
} Argus_Mesh_View;

/// @brief Device pose and scan parameters. Directions are unit vectors in
/// sensor space. Distance is the maximum path length, in meters.
typedef struct Argus_Lidar {
    const Argus_Float3* directions;
    size_t direction_count;
    Argus_Float3 position;
    Argus_Orientation orientation;
    float scale, distance;
} Argus_Lidar;

/// @brief Center, orientation, width and height in meters of an analytic
/// mirror.
typedef struct Argus_Mirror {
    Argus_Float3 position;
    Argus_Orientation orientation;
    float width, height;
} Argus_Mirror;

/// @brief Ray with a unit direction and range in meters.
typedef struct Argus_Ray {
    Argus_Float3 origin, direction;
    float max_distance;
} Argus_Ray;

/// @brief Closest hit. Distance includes reflections. Mirror is meaningful
/// when bounces is nonzero. A miss has hit set to false.
typedef struct Argus_Hit {
    Argus_Float3 position, normal;
    float distance, facing;
    uint32_t primitive;
    uint16_t mirror;
    uint8_t bounces;
    bool hit;
} Argus_Hit;

/// @brief Writes columns * rows sensor-frame directions. Both dimensions must
/// be positive. With zero vertical FOV, rows must be one.
ARGUS_BINDINGS_API Argus_Status argus_fill_uniform_pattern(
    float fov, float vertical_fov, uint32_t columns, uint32_t rows,
    Argus_Float3* out, size_t count) ARGUS_C_NOEXCEPT;

ARGUS_C_END

#endif
