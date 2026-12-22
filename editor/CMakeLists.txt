cmake_minimum_required(VERSION 3.29)

set(SRC_DIR "${PROJECT_SOURCE_DIR}/editor/src")

file(GLOB_RECURSE EDITOR_SRC_FILES CONFIGURE_DEPENDS
        "${SRC_DIR}/**.cpp"
        "${SRC_DIR}/**.hpp"
        "${SRC_DIR}/**.h"
)

set(EDITOR_NAME "${PROJECT_NAME}_editor")

option(ENABLE_CONSOLE_APPLICATION "Build the editor as a console application" OFF)

if (WIN32 AND NOT ENABLE_CONSOLE_APPLICATION)
    add_executable(${EDITOR_NAME} WIN32 ${EDITOR_SRC_FILES})
else ()
    add_executable(${EDITOR_NAME} ${EDITOR_SRC_FILES})
endif ()

if (ENABLE_CONSOLE_APPLICATION)
    target_compile_definitions(${EDITOR_NAME} PUBLIC STAR_CONSOLE_APPLICATION)
endif ()

set_target_properties(${EDITOR_NAME} PROPERTIES
        CXX_STANDARD 23
        CXX_STANDARD_REQUIRED ON
        CXX_EXTENSIONS OFF
)

source_group(TREE "${CMAKE_CURRENT_SOURCE_DIR}" PREFIX "editor" FILES ${EDITOR_SRC_FILES})

target_precompile_headers(${EDITOR_NAME} PRIVATE "${INCLUDE_DIR}/star/core/common.hpp")

target_link_libraries(${EDITOR_NAME} PUBLIC
        ${PROJECT_NAME}
        imguizmo
        lunasvg::lunasvg
        ${CMAKE_DL_LIBS}
)

target_include_directories(${EDITOR_NAME} PRIVATE
        "${SRC_DIR}"
        "${INCLUDE_DIR}"
        "${CMAKE_CURRENT_SOURCE_DIR}"
        "${BGFX_INCLUDE_DIR}"
        "${BIMG_INCLUDE_DIR}"
        "${BX_INCLUDE_DIR}"
        "${SDL3_INCLUDE_DIR}"
        "${spdlog_SOURCE_DIR}"
        "${imgui_SOURCE_DIR}"
        "${imgui_SOURCE_DIR}/misc/freetype"
        "${freetype_SOURCE_DIR}/include"
        "${CMAKE_BINARY_DIR}/include/generated/shaders"
)

if (APPLE)
    set(HOST_SYSTEM "macos")
elseif (WIN32)
    set(HOST_SYSTEM "windows")
else ()
    set(HOST_SYSTEM "linux")
endif ()
set(EDITOR_DATA_DIR "$<TARGET_FILE_DIR:${EDITOR_NAME}>")

if (APPLE)
    set(EDITOR_ICON "${CMAKE_CURRENT_SOURCE_DIR}/macos/star_engine.icns")
    set_source_files_properties("${EDITOR_ICON}" PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
    target_sources(${EDITOR_NAME} PRIVATE "${EDITOR_ICON}")
    set_target_properties(${EDITOR_NAME} PROPERTIES
            MACOSX_BUNDLE TRUE
            MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/macos/Info.plist.in"
            OUTPUT_NAME "Star Engine"
    )
    set(EDITOR_DATA_DIR "$<TARGET_BUNDLE_CONTENT_DIR:${EDITOR_NAME}>/Resources")
endif ()
set(HOST_PLAYER_DIR "${EDITOR_DATA_DIR}/players/${HOST_SYSTEM}")

add_custom_target(host_player ALL
        COMMAND ${CMAKE_COMMAND} "-DDESTINATION=${HOST_PLAYER_DIR}" "-DPLAYER=$<TARGET_FILE:${PROJECT_NAME}_player>"
                "-DMANAGED=$<TARGET_PROPERTY:${PROJECT_NAME}_player,MANAGED_DIR>"
                "-DRUNTIME=$<TARGET_PROPERTY:${PROJECT_NAME}_player,RUNTIME_DIR>"
                -P "${PROJECT_SOURCE_DIR}/scripts/stage_player.cmake"
        VERBATIM
)
add_dependencies(host_player ${PROJECT_NAME}_player)
add_dependencies(${EDITOR_NAME} host_player)

add_custom_command(TARGET ${EDITOR_NAME} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E rm -rf "${EDITOR_DATA_DIR}/assets"
        COMMAND ${CMAKE_COMMAND} -E copy_directory "${PROJECT_SOURCE_DIR}/assets" "${EDITOR_DATA_DIR}/assets"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "${bgfx_SOURCE_DIR}/bgfx/src/bgfx_shader.sh" "${EDITOR_DATA_DIR}/assets/shaders/bgfx_shader.sh"
        COMMAND ${CMAKE_COMMAND} -E make_directory "${EDITOR_DATA_DIR}/tools"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "$<TARGET_FILE:bgfx::shaderc>" "${EDITOR_DATA_DIR}/tools/shaderc${CMAKE_EXECUTABLE_SUFFIX}"
)

if (TARGET star_managed)
    get_target_property(EDITOR_MANAGED_DIR star_managed MANAGED_DIR)
    add_custom_target(editor_managed ALL
            COMMAND ${CMAKE_COMMAND} -E copy_directory_if_different "${EDITOR_MANAGED_DIR}" "${EDITOR_DATA_DIR}/managed"
            VERBATIM
    )
    add_dependencies(editor_managed star_managed)
    add_dependencies(${EDITOR_NAME} editor_managed)
endif ()

if (MSVC AND WIN32 AND NOT MSVC_VERSION VERSION_LESS 142)
    target_link_options(${EDITOR_NAME} PRIVATE $<$<CONFIG:Debug>:/INCREMENTAL>)
    target_compile_options(${EDITOR_NAME} PRIVATE $<$<CONFIG:Debug>:/ZI>)
endif ()

if (MSVC)
    target_sources(${EDITOR_NAME} PRIVATE "${PROJECT_SOURCE_DIR}/scripts/utf8.manifest")
endif ()

message(STATUS "Configured editor executable: ${EDITOR_NAME}")
