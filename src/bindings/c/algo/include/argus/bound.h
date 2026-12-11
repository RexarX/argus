#ifndef ARGUS_BOUND_H
#define ARGUS_BOUND_H

#include <argus/platform.h>

ARGUS_C_BEGIN

/// @brief Inclusive scalar bounds.
typedef struct Argus_Bound {
    float min;
    float max;
} Argus_Bound;

ARGUS_C_END

#endif
