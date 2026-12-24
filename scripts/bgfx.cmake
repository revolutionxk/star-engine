include(FetchContent)

message("BGFX")

if (STAR_PHONE)
    set(BGFX_BUILD_TOOLS OFF CACHE BOOL "Build bgfx tools" FORCE)
else ()
    set(BGFX_BUILD_TOOLS ON CACHE BOOL "Build bgfx tools" FORCE)
endif ()
set(BGFX_BUILD_TOOLS_SHADER ON CACHE BOOL "Build bgfx shader tools" FORCE)
set(BGFX_BUILD_TOOLS_TEXTURE ON CACHE BOOL "Build bgfx texture tools" FORCE)
set(BGFX_BUILD_EXAMPLES OFF CACHE BOOL "Build bgfx examples" FORCE)

FetchContent_Declare(
        bgfx
        GIT_REPOSITORY https://github.com/bkaradzic/bgfx.cmake
        GIT_TAG v1.135.9062-502
        GIT_PROGRESS TRUE
        PATCH_COMMAND ${CMAKE_COMMAND} -DREVISION=2 -P "${CMAKE_CURRENT_LIST_DIR}/patch_bgfx.cmake"
)

FetchContent_MakeAvailable(bgfx)

target_compile_definitions(bgfx PRIVATE BGFX_CONFIG_MAX_VIEWS=512)
if (ANDROID)
    target_compile_definitions(bgfx PRIVATE BGFX_CONFIG_RENDERER_VULKAN=1)
endif ()

if (STAR_PHONE)
    set(HOST_SHADERC "${STAR_HOST_BUILD}/_deps/bgfx-build/cmake/bgfx/shaderc")
    if (CMAKE_HOST_WIN32)
        string(APPEND HOST_SHADERC ".exe")
    endif ()
    if (NOT EXISTS "${HOST_SHADERC}")
        message(FATAL_ERROR "Build the engine for this computer first, and give its folder in STAR_HOST_BUILD")
    endif ()
    add_executable(bgfx::shaderc IMPORTED GLOBAL)
    set_target_properties(bgfx::shaderc PROPERTIES IMPORTED_LOCATION "${HOST_SHADERC}")
    include("${bgfx_SOURCE_DIR}/cmake/bgfxToolUtils.cmake")
endif ()
