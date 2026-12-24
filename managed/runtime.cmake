if (IOS AND CMAKE_OSX_SYSROOT MATCHES "[Ss]imulator")
    set(RUNTIME_SYSTEM "iossimulator-arm64")
elseif (IOS)
    set(RUNTIME_SYSTEM "ios-arm64")
elseif (ANDROID_ABI STREQUAL "arm64-v8a")
    set(RUNTIME_SYSTEM "android-arm64")
elseif (ANDROID_ABI STREQUAL "x86_64")
    set(RUNTIME_SYSTEM "android-x64")
elseif (APPLE AND CMAKE_SYSTEM_PROCESSOR STREQUAL "arm64")
    set(RUNTIME_SYSTEM "osx-arm64")
elseif (WIN32 AND CMAKE_SYSTEM_PROCESSOR MATCHES "AMD64|x86_64")
    set(RUNTIME_SYSTEM "win-x64")
elseif (UNIX AND CMAKE_SYSTEM_PROCESSOR STREQUAL "x86_64")
    set(RUNTIME_SYSTEM "linux-x64")
endif ()
if (RUNTIME_SYSTEM)
    set(RUNTIME_SCRIPT "${PROJECT_SOURCE_DIR}/scripts/dotnet_runtime.cmake")
    set(RUNTIME_DIR "${CMAKE_BINARY_DIR}/managed/dotnet")
    add_custom_command(
            OUTPUT "${RUNTIME_DIR}/LICENSE.TXT"
            COMMAND ${CMAKE_COMMAND} "-DSYSTEM=${RUNTIME_SYSTEM}" "-DDESTINATION=${RUNTIME_DIR}" -P "${RUNTIME_SCRIPT}"
            DEPENDS "${RUNTIME_SCRIPT}"
            COMMENT "Downloading the .NET runtime"
            VERBATIM
    )
    list(APPEND MANAGED_ASSEMBLIES "${RUNTIME_DIR}/LICENSE.TXT")
else ()
    message(STATUS "Games made here need .NET 11 on the machine of the player")
endif ()

add_custom_target(star_managed ALL DEPENDS ${MANAGED_ASSEMBLIES})
set_target_properties(star_managed PROPERTIES MANAGED_DIR "${MANAGED_DIR}" RUNTIME_DIR "${RUNTIME_DIR}")
