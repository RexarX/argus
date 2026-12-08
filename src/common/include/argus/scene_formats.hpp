#pragma once

#include <argus/detail/nostd_types.hpp>

#include <nostd/chars.hpp>
#include <nostd/string_view.hpp>

namespace argus {

/// @brief Scene file extensions Assimp 6.0.5 imports, without a leading dot.
/// @details `mesh.xml` is one extension. Bare `xml` is omitted.
inline constexpr nostd::String_View SCENE_EXTENSIONS[] = {
    "3d",   "uc",   "3ds",      "prj",     "3mf",       "ac",      "acc",
    "ac3d", "amf",  "ase",      "ask",     "b3d",       "bvh",     "csm",
    "cob",  "scn",  "dae",      "dxf",     "enff",      "nff",     "fbx",
    "gltf", "glb",  "hmp",      "ifc",     "ifczip",    "step",    "stp",
    "iqm",  "irr",  "irrmesh",  "lwo",     "lxo",       "lws",     "mot",
    "m3d",  "md2",  "md3",      "md5anim", "md5camera", "md5mesh", "mdc",
    "mdl",  "mesh", "mesh.xml", "ms3d",    "ndo",       "obj",     "off",
    "ogex", "ply",  "pmx",      "q3o",     "q3s",       "raw",     "sib",
    "smd",  "vta",  "stl",      "ter",     "usd",       "usda",    "usdc",
    "usdz", "x",    "x3d",      "x3dv",    "xgl",       "zgl",
};

/// @brief Checks that `path` ends with a supported scene extension.
/// @details The match is case-insensitive, so
/// `file.mesh.xml` matches `mesh.xml`.
/// @param path Filesystem path or file name
/// @return `true` when the suffix is in `SCENE_EXTENSIONS`
[[nodiscard]] constexpr bool is_supported_scene_path(
    nostd::String_View path) noexcept {
    const auto same = [](nostd::String_View left, nostd::String_View right) {
        if (left.size != right.size) return false;
        for (usize index = 0; index < left.size; ++index) {
            if (nostd::to_lower(left[index]) != nostd::to_lower(right[index]))
                return false;
        }
        return true;
    };

    for (const nostd::String_View extension : SCENE_EXTENSIONS) {
        if (path.size < extension.size + 1) continue;
        if (path[path.size - extension.size - 1] != '.') continue;
        const auto suffix = nostd::create_string_view(
            path.data + path.size - extension.size, extension.size);
        if (same(suffix, extension)) return true;
    }
    return false;
}

}
