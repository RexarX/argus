argus_add_c_module(
    NAME common
    CPP_TARGET argus_common
    HEADERS
        include/argus/common.h
        include/argus/import.h
        include/argus/lidar_config.h
        include/argus/mirror_config.h
        include/argus/scene_config.h
        src/scene_config_binding.hpp
    SOURCES
        src/config.cpp
        src/import.cpp
)
