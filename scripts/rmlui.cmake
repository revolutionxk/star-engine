include(FetchContent)

message("RmlUi")

set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
set(RMLUI_SVG_PLUGIN ON CACHE BOOL "" FORCE)
set(RMLUI_SAMPLES OFF CACHE BOOL "" FORCE)
set(RMLUI_PRECOMPILED_HEADERS OFF CACHE BOOL "" FORCE)

if (NOT TARGET Freetype::Freetype)
    add_library(Freetype::Freetype ALIAS freetype)
endif ()
file(WRITE "${CMAKE_FIND_PACKAGE_REDIRECTS_DIR}/freetype-config.cmake" "set(Freetype_FOUND TRUE)\n")
file(WRITE "${CMAKE_FIND_PACKAGE_REDIRECTS_DIR}/lunasvg-config.cmake" "set(lunasvg_FOUND TRUE)\n")

file(SHA256 "${CMAKE_CURRENT_LIST_DIR}/rmlui.patch" RMLUI_PATCH_HASH)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_LIST_DIR}/rmlui.patch")

FetchContent_Declare(
        rmlui
        GIT_REPOSITORY https://github.com/mikke89/RmlUi.git
        GIT_TAG 6.3
        GIT_SHALLOW TRUE
        PATCH_COMMAND ${CMAKE_COMMAND} -DREVISION=${RMLUI_PATCH_HASH} -P "${CMAKE_CURRENT_LIST_DIR}/patch_rmlui.cmake"
)

FetchContent_MakeAvailable(rmlui)
