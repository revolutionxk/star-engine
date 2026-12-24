cmake_minimum_required(VERSION 3.29)

include("${CMAKE_SOURCE_DIR}/scripts/catch2.cmake")

set(TEST_DIR "${CMAKE_CURRENT_SOURCE_DIR}")

file(GLOB_RECURSE TEST_SRC_FILES CONFIGURE_DEPENDS
    "${TEST_DIR}/src/**.cpp"
    "${TEST_DIR}/src/**.hpp"
    "${TEST_DIR}/src/**.h"
)

set(TEST_TARGET "star_engine_tests")

add_executable(${TEST_TARGET} ${TEST_SRC_FILES}
    "${CMAKE_SOURCE_DIR}/editor/src/core/asset_importer.cpp"
    "${CMAKE_SOURCE_DIR}/editor/src/core/asset_kinds.cpp"
    "${CMAKE_SOURCE_DIR}/editor/src/core/color.cpp"
    "${CMAKE_SOURCE_DIR}/editor/src/core/dock_drop.cpp"
    "${CMAKE_SOURCE_DIR}/editor/src/core/dock_tree.cpp"
    "${CMAKE_SOURCE_DIR}/editor/src/core/light_aim.cpp"
    "${CMAKE_SOURCE_DIR}/editor/src/core/log_history.cpp"
    "${CMAKE_SOURCE_DIR}/editor/src/core/log_text.cpp"
    "${CMAKE_SOURCE_DIR}/editor/src/core/notifications.cpp"
    "${CMAKE_SOURCE_DIR}/editor/src/core/preferences.cpp"
    "${CMAKE_SOURCE_DIR}/editor/src/core/presets.cpp"
    "${CMAKE_SOURCE_DIR}/editor/src/core/project_manager.cpp"
    "${CMAKE_SOURCE_DIR}/editor/src/core/visuals.cpp"
    "${CMAKE_SOURCE_DIR}/editor/src/panels/console_panel.cpp"
    "${CMAKE_SOURCE_DIR}/editor/src/ui/color_picker.cpp"
    "${CMAKE_SOURCE_DIR}/editor/src/ui/dock.cpp"
    "${CMAKE_SOURCE_DIR}/editor/src/ui/fields.cpp"
    "${CMAKE_SOURCE_DIR}/editor/src/ui/layouts.cpp"
    "${CMAKE_SOURCE_DIR}/editor/src/ui/popups.cpp"
    "${CMAKE_SOURCE_DIR}/editor/src/ui/properties.cpp"
    "${CMAKE_SOURCE_DIR}/editor/src/ui/curve_fields.cpp"
)

set_target_properties(${TEST_TARGET} PROPERTIES
    CXX_STANDARD 23
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF
)

target_include_directories(${TEST_TARGET} PRIVATE
    "${SRC_DIR}"
    "${INCLUDE_DIR}"
    "${TEST_DIR}/src"
    "${CMAKE_SOURCE_DIR}/editor/src"
)

target_compile_definitions(${TEST_TARGET} PRIVATE
    STAR_TEST_ASSET_DIR="${CMAKE_SOURCE_DIR}/assets"
)

target_precompile_headers(${TEST_TARGET} PRIVATE "${INCLUDE_DIR}/star/core/common.hpp")

target_link_libraries(${TEST_TARGET} PRIVATE
    ${PROJECT_NAME}
    Catch2::Catch2WithMain
)

catch_discover_tests(${TEST_TARGET})

message(STATUS "Configured test: ${TEST_TARGET}")

if (APPLE OR WIN32)
    add_subdirectory(pictures)
endif ()
