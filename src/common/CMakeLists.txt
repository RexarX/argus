include(FetchContent)
FetchContent_Declare(argus_yyjson
    URL https://codeload.github.com/ibireme/yyjson/tar.gz/refs/tags/0.13.0
    URL_HASH SHA256=34e0f62a2bc11ab20d601e8ca1cc2b2079503aa45119a19133d89d19b94a0fae
    SOURCE_SUBDIR src
)
FetchContent_MakeAvailable(argus_yyjson)
add_library(argus_yyjson_objects OBJECT "${argus_yyjson_SOURCE_DIR}/src/yyjson.c")
set_target_properties(argus_yyjson_objects PROPERTIES
    C_VISIBILITY_PRESET hidden
    POSITION_INDEPENDENT_CODE ON
)
target_compile_definitions(argus_yyjson_objects PRIVATE
    YYJSON_DISABLE_FILE=1
    YYJSON_READER_DEPTH_LIMIT=32
)

set(ARGUS_COMMON_HEADERS
    include/argus/camera.hpp
    include/argus/common.hpp
    include/argus/component_pool.hpp
    include/argus/entity.hpp
    include/argus/entity_manager.hpp
    include/argus/handle.hpp
    include/argus/import.hpp
    include/argus/device_config.hpp
    include/argus/lidar_config.hpp
    include/argus/mirror_config.hpp
    include/argus/scene_config.hpp
    include/argus/scene_formats.hpp
    include/argus/slot_map.hpp
)

set(ARGUS_COMMON_SOURCES
    src/entity_manager.cpp
    src/import.cpp
    src/json_reflect.cpp
    src/lidar_config.cpp
    src/mirror_config.cpp
    src/scene_config.cpp
    src/resource_files.cpp
    $<TARGET_OBJECTS:argus_yyjson_objects>
)

add_library(argus_common STATIC ${ARGUS_COMMON_HEADERS} ${ARGUS_COMMON_SOURCES})
add_library(argus::common ALIAS argus_common)

set_target_properties(argus_common PROPERTIES
    OUTPUT_NAME argus_common
    EXPORT_NAME common
    VERSION ${PROJECT_VERSION}
    SOVERSION ${PROJECT_VERSION_MAJOR}
    POSITION_INDEPENDENT_CODE ON
)

argus_apply_conventions(argus_common)
argus_target_set_output_dirs(argus_common)
argus_target_set_folder(argus_common "common")

target_include_directories(argus_common
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
)
target_include_directories(argus_common SYSTEM PRIVATE "${argus_yyjson_SOURCE_DIR}/src")
target_compile_definitions(argus_common PRIVATE
    YYJSON_DISABLE_FILE=1
    YYJSON_READER_DEPTH_LIMIT=32
)

target_link_libraries(argus_common
    PUBLIC argus::core
    PRIVATE argus::lib::assimp
)

if(ARGUS_ENABLE_INSTALL)
  install(FILES "${argus_yyjson_SOURCE_DIR}/LICENSE"
      DESTINATION ${CMAKE_INSTALL_DATADIR}/licenses/argus RENAME yyjson-LICENSE)
  install(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/include/"
      DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
      FILES_MATCHING PATTERN "*.hpp" PATTERN "*.h" PATTERN "*.inl"
  )
endif()
