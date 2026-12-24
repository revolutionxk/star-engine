include(FetchContent)

FetchContent_Declare(
        miniaudio
        GIT_REPOSITORY https://github.com/mackron/miniaudio.git
        GIT_TAG 0.11.26
        GIT_SHALLOW TRUE
        SOURCE_SUBDIR none
)

FetchContent_MakeAvailable(miniaudio)

add_library(miniaudio INTERFACE)
target_include_directories(miniaudio SYSTEM INTERFACE "${miniaudio_SOURCE_DIR}")
target_compile_definitions(miniaudio INTERFACE MA_NO_ENCODING MA_NO_GENERATION MA_NO_RESOURCE_MANAGER)
if (APPLE)
    target_compile_definitions(miniaudio INTERFACE MA_NO_RUNTIME_LINKING)
    target_link_libraries(miniaudio INTERFACE
            "-framework CoreFoundation" "-framework CoreAudio" "-framework AudioToolbox"
    )
    if (IOS)
        target_link_libraries(miniaudio INTERFACE "-framework AVFoundation")
    endif ()
endif ()
