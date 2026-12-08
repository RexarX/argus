set(ARGUS_GUI_HEADERS
    include/argus/gui/app.hpp
)

set(ARGUS_GUI_SOURCES
    src/main.cpp
)

set(ARGUS_GUI_FILES
    ${ARGUS_GUI_HEADERS}
    ${ARGUS_GUI_SOURCES}
)

add_executable(argus_gui ${ARGUS_GUI_FILES})

argus_apply_conventions(argus_gui)
argus_target_set_output_dirs(argus_gui CUSTOM_FOLDER gui)
argus_target_set_folder(argus_gui "gui")

target_include_directories(argus_gui PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_link_libraries(argus_gui PRIVATE
    argus::core
    argus::common
    argus::sim
    argus::lib::assimp
    argus::lib::raylib
    argus::lib::rlimgui
    argus::lib::imgui
    argus::lib::implot
    argus::lib::imguizmo
    argus::lib::nfd
)

add_custom_command(TARGET argus_gui POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${PROJECT_SOURCE_DIR}/assets"
        "$<TARGET_FILE_DIR:argus_gui>/assets"
    VERBATIM
)

argus_target_copy_embree_runtime(argus_gui)
