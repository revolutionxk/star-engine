include(FetchContent)

FetchContent_Declare(
        bc7enc
        GIT_REPOSITORY https://github.com/richgel999/bc7enc_rdo.git
        GIT_TAG        b9438627eef73a1157e84201b6fa6eb2ffd6d9f0
        SOURCE_SUBDIR  none
)

FetchContent_MakeAvailable(bc7enc)

add_library(bc7enc STATIC "${bc7enc_SOURCE_DIR}/bc7enc.cpp" "${bc7enc_SOURCE_DIR}/rgbcx.cpp")
target_include_directories(bc7enc SYSTEM PUBLIC "${bc7enc_SOURCE_DIR}")
if (MSVC)
    target_compile_options(bc7enc PRIVATE /w)
else ()
    target_compile_options(bc7enc PRIVATE -w -O2)
endif ()
