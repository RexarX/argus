set(ARGUS_C_ALGO_HEADERS
    include/argus/algo.h
    include/argus/bound.h
    include/argus/coverage.h
    include/argus/optimize.h
    include/argus/placement.h
    include/argus/scene_placement.h
    include/argus/target.h
    include/argus/workspace.h
)

argus_add_c_module(
    NAME algo
    CPP_TARGET argus_algo
    HEADERS ${ARGUS_C_ALGO_HEADERS}
    SOURCES
        src/algo_binding.hpp
        src/coverage.cpp
        src/optimize.cpp
        src/placement.cpp
        src/scene_placement.cpp
        src/target.cpp
)
