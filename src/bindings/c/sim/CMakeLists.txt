set(ARGUS_C_SIM_HEADERS
    include/argus/sim.h
    include/argus/sim/backend.h
    include/argus/sim/id.h
    include/argus/sim/instance.h
    include/argus/sim/scan.h
    include/argus/sim/scene/manager.h
    include/argus/sim/scene/scene.h
    include/argus/sim/systems/entities.h
    include/argus/sim/systems/scan.h
    include/argus/sim/systems/trace.h
    include/argus/sim/world.h
    src/id_binding.hpp
    src/sim_binding.hpp
    src/world_binding.hpp
)

argus_add_c_module(
    NAME sim
    CPP_TARGET argus_sim
    HEADERS ${ARGUS_C_SIM_HEADERS}
    SOURCES
        src/backend.cpp
        src/instance.cpp
        src/scene/scene.cpp
        src/scan.cpp
        src/world.cpp
        src/scene/manager.cpp
        src/systems/entities.cpp
        src/systems/trace.cpp
        src/systems/scan.cpp
)
