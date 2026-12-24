include(FetchContent)

FetchContent_Declare(
        enet
        GIT_REPOSITORY https://github.com/lsalzman/enet.git
        GIT_TAG 2662c0de09e36f2a2030ccc2c528a3e4c9e8138a
        SOURCE_SUBDIR none
)

FetchContent_MakeAvailable(enet)

file(GLOB ENET_SOURCES "${enet_SOURCE_DIR}/*.c")
add_library(enet STATIC ${ENET_SOURCES})
target_include_directories(enet SYSTEM PUBLIC "${enet_SOURCE_DIR}/include")
if (WIN32)
    target_link_libraries(enet PUBLIC winmm ws2_32)
    target_compile_options(enet PRIVATE /w)
else ()
    target_compile_options(enet PRIVATE -w -O2)
    target_compile_definitions(enet PRIVATE HAS_POLL=1 HAS_FCNTL=1 HAS_INET_PTON=1 HAS_INET_NTOP=1 HAS_MSGHDR_FLAGS=1
            HAS_SOCKLEN_T=1 HAS_GETADDRINFO=1 HAS_GETNAMEINFO=1)
endif ()
