include(FetchContent)

# stb is a header-only collection (we use stb_image.h). No releases exist, so pin a commit.
FetchContent_Declare(
        stb
        GIT_REPOSITORY https://github.com/nothings/stb.git
        GIT_TAG        21866938dc8288aec83f31bb02e655a0d3847cd7
)

FetchContent_MakeAvailable(stb)

add_library(stb INTERFACE)
target_include_directories(stb INTERFACE "${stb_SOURCE_DIR}")
