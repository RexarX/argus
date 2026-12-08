#pragma once

#include <argus/detail/nostd_types.hpp>

#include <argus/platform.h>
#include <argus/error.hpp>
#include <argus/sim/instance.hpp>
#include <argus/types.hpp>

#include <nostd/slice.hpp>

namespace argus::sim {

/// @brief Pointer-sized owner of one committed scene.
/// @details `create_scene` returns it. The scene owns the acceleration
/// structure built from the mesh. The instance it was created on does not.
/// One instance can have many live scenes. Null until `create_scene` returns
/// it. The pointed-to object starts with that backend's function table.
struct Scene {
    void* ptr = nullptr;
};

/// @brief Checks whether the handle names a backend object.
/// @param handle Handle to check
/// @return True when the stored pointer is non-null
[[nodiscard]] constexpr bool is_valid(Scene handle) noexcept {
    return handle.ptr != nullptr;
}

/// @brief User-supplied ray caster.
/// @details `trace` replaces built-in intersection. `user` is passed through
/// unchanged. A simulator can trace with its own line tests and leave the
/// mesh export for an offline `Embree` scene. `trace` writes one hit per ray.
struct User_Trace {
    using Function = Result<void> (*)(void* user, nostd::Slice<const Ray> rays,
                                      nostd::Slice<Hit> hits) noexcept;

    Function trace = nullptr;
    void* user     = nullptr;
};

/// @brief Native API of this scene.
/// @param scene Scene to query
/// @return Backend that created the scene
/// @warning Asserts if `scene` is null.
[[nodiscard]] ARGUS_API Backend backend_of(Scene scene) noexcept;

/// @brief Creates a scene of `mesh` on `instance`.
/// @details Copies `mesh` into the backend. Does not store it on `instance`.
/// Empty geometry is valid. Each call creates another scene, so one instance
/// can have many live scenes. `mesh` spans need to live only for this call.
/// @param instance Instance that creates the scene
/// @param mesh Indexed triangle mesh to commit
/// @return The scene, `Error::UNSUPPORTED` if `instance` cannot create a
/// mesh scene, or another recoverable `Error` from the backend
/// @warning Asserts if `instance` is null.
[[nodiscard]] ARGUS_API auto create_scene(Instance instance,
                                          const Mesh_View& mesh) noexcept
    -> Result<Scene>;

/// @brief Creates a callback scene of `trace` on `instance`.
/// @details Copies the function and user pointer into the scene. Does not
/// store them on `instance`. Each call creates another scene.
/// @param instance Callback instance
/// @param trace Callback and user pointer. `trace.trace` is required
/// @return The scene, or `Error::UNSUPPORTED` if `instance` has no callback
/// caster
/// @warning Asserts in next cases:
/// - If `instance` is null.
/// - If `trace.trace` is null.
[[nodiscard]] ARGUS_API auto create_scene(Instance instance,
                                          const User_Trace& trace) noexcept
    -> Result<Scene>;

/// @brief Releases a scene and the acceleration structure it stores.
/// @details Null is a no-op. Does not clear the caller's `Scene`. Does not
/// release the instance the scene was created on.
/// @param scene Scene to destroy
ARGUS_API void destroy(Scene scene) noexcept;

/// @brief Intersects one ray per element of `rays` with `scene`.
/// @details A scene may be traced from several threads. Do not `destroy` it
/// during those traces. Directions are unit length. On a miss, `hit` is
/// false and the other fields are zero.
/// @param scene Scene to query
/// @param rays Rays to intersect
/// @param hits Output hits, one per ray
/// @return Nothing, or a recoverable `Error` from the backend
/// @warning Asserts in next cases:
/// - If `scene` is null.
/// - If `rays` and `hits` differ in size.
[[nodiscard]] ARGUS_API auto trace(Scene scene, nostd::Slice<const Ray> rays,
                                   nostd::Slice<Hit> hits) noexcept
    -> Result<void>;

}
