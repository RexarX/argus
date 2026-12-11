#ifndef ARGUS_SIM_ID_H
#define ARGUS_SIM_ID_H

#include <stdint.h>

/// @brief Generational entity, loaded scene, or mesh ID. Zero is empty.
typedef struct Argus_Id {
    uint32_t index, generation;
} Argus_Id;

#endif
