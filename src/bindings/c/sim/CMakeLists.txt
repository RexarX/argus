set(ARGUS_C_SIM_HEADERS
    include/argus/sim/scene/manager.h
    include/argus/sim/scene/scene.h
    include/argus/sim/systems/entities.h
    include/argus/sim/systems/scan.h
    include/argus/sim/systems/trace.h
    include/argus/sim/backend.h
    include/argus/sim/id.h
    include/argus/sim/instance.h
    include/argus/sim/scan.h
    include/argus/sim.h
    include/argus/sim/world.h
)

argus_add_c_module(
    NAME sim
    CPP_TARGET argus_sim
    HEADERS ${ARGUS_C_SIM_HEADERS}
    SOURCES
        src/scene/manager.cpp
        src/scene/scene.cpp
        src/systems/entities.cpp
        src/systems/scan.cpp
        src/systems/trace.cpp
        src/backend.cpp
        src/id_binding.hpp
        src/instance.cpp
        src/sim_binding.hpp
        src/scan.cpp
        src/world.cpp
        src/world_binding.hpp
)
