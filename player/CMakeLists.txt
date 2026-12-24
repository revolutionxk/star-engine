cmake_minimum_required(VERSION 3.29)

file(GLOB_RECURSE PLAYER_SRC_FILES CONFIGURE_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/*.hpp"
)

set(PLAYER_NAME "${PROJECT_NAME}_player")

if (ANDROID)
    add_library(${PLAYER_NAME} SHARED ${PLAYER_SRC_FILES})
elseif (WIN32)
    add_executable(${PLAYER_NAME} WIN32 ${PLAYER_SRC_FILES})
else ()
    add_executable(${PLAYER_NAME} ${PLAYER_SRC_FILES})
endif ()

set_target_properties(${PLAYER_NAME} PROPERTIES
        CXX_STANDARD 23
        CXX_STANDARD_REQUIRED ON
        CXX_EXTENSIONS OFF
)

source_group(TREE "${CMAKE_CURRENT_SOURCE_DIR}" PREFIX "player" FILES ${PLAYER_SRC_FILES})

target_precompile_headers(${PLAYER_NAME} PRIVATE "${INCLUDE_DIR}/star/core/common.hpp")

target_link_libraries(${PLAYER_NAME} PRIVATE ${PROJECT_NAME})

target_include_directories(${PLAYER_NAME} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")

if (MSVC)
    target_sources(${PLAYER_NAME} PRIVATE "${PROJECT_SOURCE_DIR}/scripts/utf8.manifest")
endif ()

if (UNIX AND NOT APPLE AND NOT ANDROID)
    target_link_options(${PLAYER_NAME} PRIVATE -static-libstdc++ -static-libgcc)
endif ()

if (TARGET star_managed)
    get_target_property(PLAYER_MANAGED_DIR star_managed MANAGED_DIR)
    get_target_property(PLAYER_RUNTIME_DIR star_managed RUNTIME_DIR)
    set_target_properties(${PLAYER_NAME} PROPERTIES
            MANAGED_DIR "${PLAYER_MANAGED_DIR}"
            RUNTIME_DIR "${PLAYER_RUNTIME_DIR}"
    )
    add_dependencies(${PLAYER_NAME} star_managed)
endif ()

if (STAR_PHONE)
    if (CMAKE_HOST_APPLE)
        set(PLAYERS_DIR "${STAR_HOST_BUILD}/editor/Star Engine.app/Contents/Resources/players")
    else ()
        set(PLAYERS_DIR "${STAR_HOST_BUILD}/editor/players")
    endif ()
    if (ANDROID)
        set(PLAYER_SYSTEM "android/${ANDROID_ABI}")
        include(android/classes.cmake)
    elseif (CMAKE_OSX_SYSROOT MATCHES "[Ss]imulator")
        set(PLAYER_SYSTEM "ios-simulator")
    else ()
        set(PLAYER_SYSTEM "ios")
    endif ()
    set_target_properties(${PLAYER_NAME} PROPERTIES MACOSX_BUNDLE FALSE)
    add_custom_command(TARGET ${PLAYER_NAME} POST_BUILD
            COMMAND ${CMAKE_COMMAND} "-DDESTINATION=${PLAYERS_DIR}/${PLAYER_SYSTEM}"
                    "-DPLAYER=$<TARGET_FILE:${PLAYER_NAME}>" "-DMANAGED=${PLAYER_MANAGED_DIR}"
                    "-DRUNTIME=${PLAYER_RUNTIME_DIR}" "-DSTRIP=$<$<BOOL:${ANDROID}>:${CMAKE_STRIP}>" -P "${PROJECT_SOURCE_DIR}/scripts/stage_player.cmake"
            VERBATIM
    )
endif ()

message(STATUS "Configured player executable: ${PLAYER_NAME}")
