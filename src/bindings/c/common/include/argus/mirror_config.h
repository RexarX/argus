#ifndef ARGUS_MIRROR_CONFIG_H
#define ARGUS_MIRROR_CONFIG_H

#include <argus/platform.h>
#include <argus/types.h>

ARGUS_C_BEGIN

/// @brief Owned mirror preset.
typedef struct Argus_Mirror_Config Argus_Mirror_Config;

/// @brief Loads a mirror preset from a UTF-8 path.
ARGUS_BINDINGS_API Argus_Status argus_load_mirror_config(
    const char* path, Argus_Mirror_Config** out) ARGUS_C_NOEXCEPT;

/// @brief Saves a mirror preset to a UTF-8 path.
ARGUS_BINDINGS_API Argus_Status argus_save_mirror_config(
    const Argus_Mirror_Config* config, const char* path) ARGUS_C_NOEXCEPT;

/// @brief Releases a mirror preset. Null is a no-op.
ARGUS_BINDINGS_API void argus_destroy_mirror_config(
    Argus_Mirror_Config* config) ARGUS_C_NOEXCEPT;

ARGUS_C_END

#endif
