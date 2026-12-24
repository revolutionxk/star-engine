set(SHADER_HEADERS_DIR "${CMAKE_BINARY_DIR}/include/generated/shaders")
set(VARYINGS "${PROJECT_SOURCE_DIR}/assets/shaders/varying.def.sc")
file(GLOB_RECURSE SHADER_INCLUDES CONFIGURE_DEPENDS "assets/shaders/*.sh")

if (WIN32)
    set(SHADER_TARGETS "dx11 s_5_0 WINDOWS" "spv spirv LINUX" "glsl 430 LINUX")
elseif (ANDROID)
    set(SHADER_TARGETS "spv spirv ANDROID")
elseif (IOS)
    set(SHADER_TARGETS "mtl metal IOS")
elseif (APPLE)
    set(SHADER_TARGETS "mtl metal OSX" "spv spirv LINUX")
else ()
    set(SHADER_TARGETS "spv spirv LINUX" "glsl 430 LINUX" "essl 320_es LINUX")
endif ()

function(compile_shaders TYPE)
    foreach (SHADER IN LISTS ARGN)
        get_filename_component(NAME "${SHADER}" NAME_WE)
        set(HEADERS "")
        set(COMMANDS "")
        foreach (TARGET IN LISTS SHADER_TARGETS)
            separate_arguments(TARGET)
            list(GET TARGET 0 LANGUAGE)
            list(GET TARGET 1 PROFILE)
            list(GET TARGET 2 PLATFORM)
            set(HEADER "${SHADER_HEADERS_DIR}/${LANGUAGE}/${NAME}.h")
            _bgfx_shaderc_parse(
                    CLI
                    BIN2C ${NAME}_${LANGUAGE}
                    ${TYPE} ${PLATFORM}
                    FILE "${PROJECT_SOURCE_DIR}/${SHADER}"
                    OUTPUT "${HEADER}"
                    PROFILE ${PROFILE}
                    O 3
                    VARYINGDEF "${VARYINGS}"
                    INCLUDES "${bgfx_SOURCE_DIR}/bgfx/src" "${PROJECT_SOURCE_DIR}/assets/shaders"
            )
            list(APPEND HEADERS "${HEADER}")
            list(APPEND COMMANDS COMMAND bgfx::shaderc ${CLI})
        endforeach ()
        add_custom_command(
                OUTPUT ${HEADERS}
                ${COMMANDS}
                MAIN_DEPENDENCY "${PROJECT_SOURCE_DIR}/${SHADER}"
                DEPENDS "${VARYINGS}" ${SHADER_INCLUDES}
        )
        list(APPEND ALL_HEADERS ${HEADERS})
    endforeach ()
    set(ALL_HEADERS ${ALL_HEADERS} PARENT_SCOPE)
endfunction()

foreach (TARGET IN LISTS SHADER_TARGETS)
    string(REGEX MATCH "^[a-z0-9]+" LANGUAGE "${TARGET}")
    file(MAKE_DIRECTORY "${SHADER_HEADERS_DIR}/${LANGUAGE}")
endforeach ()

file(GLOB_RECURSE VERTEX_SHADERS CONFIGURE_DEPENDS RELATIVE "${PROJECT_SOURCE_DIR}" "assets/shaders/v_*.sc")
file(GLOB_RECURSE FRAGMENT_SHADERS CONFIGURE_DEPENDS RELATIVE "${PROJECT_SOURCE_DIR}" "assets/shaders/f_*.sc")
file(GLOB_RECURSE COMPUTE_SHADERS CONFIGURE_DEPENDS RELATIVE "${PROJECT_SOURCE_DIR}" "assets/shaders/c_*.sc")
set(ALL_HEADERS "")
compile_shaders(VERTEX ${VERTEX_SHADERS})
compile_shaders(FRAGMENT ${FRAGMENT_SHADERS})
compile_shaders(COMPUTE ${COMPUTE_SHADERS})

set(EMBEDDED_SHADER_INCLUDES "#pragma once\n\n#include <bgfx/embedded_shader.h>\n\n")
foreach (MACRO "DXBC dx11" "METAL mtl" "SPIRV spv" "GLSL glsl" "ESSL essl")
    separate_arguments(MACRO)
    list(GET MACRO 0 NAME)
    list(GET MACRO 1 LANGUAGE)
    if (NOT "${SHADER_TARGETS}" MATCHES "(^|;)${LANGUAGE} ")
        string(APPEND EMBEDDED_SHADER_INCLUDES
                "#undef BGFX_EMBEDDED_SHADER_${NAME}\n#define BGFX_EMBEDDED_SHADER_${NAME}(...)\n")
    endif ()
endforeach ()
foreach (HEADER IN LISTS ALL_HEADERS)
    file(RELATIVE_PATH HEADER_NAME "${SHADER_HEADERS_DIR}" "${HEADER}")
    string(APPEND EMBEDDED_SHADER_INCLUDES "#include <${HEADER_NAME}>\n")
endforeach ()
file(CONFIGURE OUTPUT "${SHADER_HEADERS_DIR}/embedded_shaders.hpp" CONTENT "${EMBEDDED_SHADER_INCLUDES}")

add_custom_target(compile_shaders DEPENDS ${ALL_HEADERS})
add_library(shaders INTERFACE)
add_dependencies(shaders compile_shaders)
target_include_directories(shaders INTERFACE "${SHADER_HEADERS_DIR}")
