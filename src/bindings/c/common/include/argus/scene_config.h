#ifndef ARGUS_SCENE_CONFIG_H
#define ARGUS_SCENE_CONFIG_H

#include <argus/platform.h>
#include <argus/types.h>

ARGUS_C_BEGIN

/// @brief Owned scene configuration for file I/O and placement.
typedef struct Argus_Scene_Config Argus_Scene_Config;

/// @brief Loads a scene configuration from a UTF-8 path.
ARGUS_BINDINGS_API Argus_Status argus_load_scene_config(
    const char* path, Argus_Scene_Config** out) ARGUS_C_NOEXCEPT;

/// @brief Saves a scene configuration to a UTF-8 path.
ARGUS_BINDINGS_API Argus_Status argus_save_scene_config(
    const Argus_Scene_Config* config, const char* path) ARGUS_C_NOEXCEPT;

/// @brief Releases a scene configuration. Null is a no-op.
ARGUS_BINDINGS_API void argus_destroy_scene_config(
    Argus_Scene_Config* config) ARGUS_C_NOEXCEPT;

/// @brief Validates scene data and asset paths without importing geometry.
ARGUS_BINDINGS_API Argus_Status argus_validate_scene_config(
    const Argus_Scene_Config* config) ARGUS_C_NOEXCEPT;

/// @brief Appends a device from a UTF-8 preset path using a unique device ID.
/// A failed import leaves the configuration intact.
ARGUS_BINDINGS_API Argus_Status argus_import_device_preset(
    Argus_Scene_Config* config, const char* path,
    const char* id) ARGUS_C_NOEXCEPT;

ARGUS_C_END

#endif
