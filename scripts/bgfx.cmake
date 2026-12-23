include(FetchContent)

message("BGFX")

set(BGFX_BUILD_TOOLS ON CACHE BOOL "Build bgfx tools" FORCE)
set(BGFX_BUILD_TOOLS_SHADER ON CACHE BOOL "Build bgfx shader tools" FORCE)
set(BGFX_BUILD_TOOLS_TEXTURE ON CACHE BOOL "Build bgfx texture tools" FORCE)
set(BGFX_BUILD_EXAMPLES OFF CACHE BOOL "Build bgfx examples" FORCE)

FetchContent_Declare(
        bgfx
        GIT_REPOSITORY https://github.com/bkaradzic/bgfx.cmake
        GIT_TAG v1.135.9062-502
        GIT_PROGRESS TRUE
        PATCH_COMMAND ${CMAKE_COMMAND} -DREVISION=1 -P "${CMAKE_CURRENT_LIST_DIR}/patch_bgfx.cmake"
)

FetchContent_MakeAvailable(bgfx)

target_compile_definitions(bgfx PRIVATE BGFX_CONFIG_MAX_VIEWS=512)
