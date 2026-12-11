set(_argus_python_sources
    argus/src/module.cpp
    core/src/data.cpp
    core/src/log.cpp
)

set(_argus_python_libs argus::core)

if(ARGUS_BUILD_COMMON)
  list(APPEND _argus_python_sources common/src/module.cpp)
  list(APPEND _argus_python_libs argus::common)
endif()

if(ARGUS_BUILD_ALGO)
  list(APPEND _argus_python_sources
    algo/src/module.cpp
    algo/src/coverage.cpp
    algo/src/optimize.cpp
    algo/src/placement.cpp
    algo/src/scene_placement.cpp
    algo/src/target.cpp)
  list(APPEND _argus_python_libs argus::algo)
endif()

if(ARGUS_BUILD_SIM)
  list(APPEND _argus_python_sources
    sim/src/module.cpp
    sim/src/backend.cpp
    sim/src/instance.cpp
    sim/src/scene/scene.cpp
    sim/src/scan.cpp
    sim/src/world.cpp
    sim/src/scene/manager.cpp
    sim/src/systems/entities.cpp
    sim/src/systems/trace.cpp
    sim/src/systems/scan.cpp)
  list(APPEND _argus_python_libs argus::sim)
endif()

pybind11_add_module(argus_python ${_argus_python_sources})
if(ARGUS_BUILD_SHARED)
  target_link_libraries(argus_python PRIVATE argus::argus)
else()
  target_link_libraries(argus_python PRIVATE ${_argus_python_libs})
endif()

# `argus.<abi>.pyd`. The ABI suffix is the CPython tag (for example
# `.cp314-win_amd64`), not the argus version. Enabled APIs are registered on
# this module.
# Embree's shared libraries are copied beside this file.
set_target_properties(argus_python PROPERTIES OUTPUT_NAME "argus")

argus_apply_conventions(argus_python ALLOW_EXCEPTIONS)
argus_target_set_output_dirs(argus_python CUSTOM_FOLDER python)
argus_target_set_folder(argus_python "bindings/python")

if(MSVC OR (CMAKE_CXX_COMPILER_ID STREQUAL "Clang"
    AND CMAKE_CXX_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC"))
  target_compile_options(argus_python PRIVATE /EHsc /GR)
  target_compile_definitions(argus_python PRIVATE _HAS_EXCEPTIONS=1)
else()
  target_compile_options(argus_python PRIVATE -fexceptions -frtti)
endif()

target_include_directories(argus_python PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/..
    ${CMAKE_CURRENT_SOURCE_DIR}/argus/src
    ${CMAKE_CURRENT_SOURCE_DIR}/common/src
)

if(ARGUS_ENABLE_EMBREE_BACKEND AND TARGET argus_sim)
  argus_target_link_embree(argus_python)
  argus_target_copy_embree_runtime(argus_python)
endif()
argus_target_copy_windows_runtime(argus_python)

if(ARGUS_DEVELOPER_MODE AND ARGUS_ENABLE_SANITIZERS AND ARGUS_SANITIZER_ADDRESS
   AND CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
  get_filename_component(_msvc_bin "${CMAKE_CXX_COMPILER}" DIRECTORY)
  file(GLOB _asan_runtime "${_msvc_bin}/clang_rt.asan_dynamic-*.dll")
  if(_asan_runtime)
    add_custom_command(TARGET argus_python POST_BUILD
        COMMAND "$<$<CONFIG:Debug>:${CMAKE_COMMAND};-E;copy_if_different;${_asan_runtime};$<TARGET_FILE_DIR:argus_python>>"
        COMMAND_EXPAND_LISTS
        VERBATIM
    )
  endif()
endif()
