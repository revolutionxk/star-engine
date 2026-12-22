cmake_minimum_required(VERSION 3.29)

add_executable(star_bindings generator/main.cpp)
set_target_properties(star_bindings PROPERTIES CXX_STANDARD 23 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
target_link_libraries(star_bindings PRIVATE ${PROJECT_NAME})

find_program(DOTNET_EXECUTABLE dotnet)
if (NOT DOTNET_EXECUTABLE)
    message(STATUS "C# scripts are off, the .NET SDK was not found")
    return()
endif ()
execute_process(COMMAND "${DOTNET_EXECUTABLE}" --list-sdks OUTPUT_VARIABLE DOTNET_SDKS ERROR_QUIET)
if (NOT DOTNET_SDKS MATCHES "(^|\n)(1[1-9]|[2-9][0-9])\\.")
    message(STATUS "C# scripts are off, they need the .NET 11 SDK")
    return()
endif ()

set(GENERATED_DIR "${CMAKE_BINARY_DIR}/managed/generated")
set(MANAGED_DIR "${CMAKE_BINARY_DIR}/managed/output")
set(GENERATED "${GENERATED_DIR}/Functions.g.cs" "${GENERATED_DIR}/Components.g.cs" "${GENERATED_DIR}/Queries.g.cs")
file(GLOB_RECURSE MANAGED_SOURCES CONFIGURE_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/Star.Engine/*.cs"
        "${CMAKE_CURRENT_SOURCE_DIR}/Star.Compiler/*.cs"
)

file(CONFIGURE OUTPUT "${CMAKE_CURRENT_SOURCE_DIR}/Local.props" CONTENT [[<Project>
  <PropertyGroup>
    <StarBuild>@CMAKE_BINARY_DIR@/</StarBuild>
  </PropertyGroup>
</Project>
]] @ONLY)

add_custom_command(
        OUTPUT ${GENERATED}
        COMMAND star_bindings "${GENERATED_DIR}"
        DEPENDS star_bindings
        VERBATIM
)

set(MANAGED_ASSEMBLIES "")
foreach (assembly IN ITEMS Star.Engine Star.Compiler)
    set(project "${CMAKE_CURRENT_SOURCE_DIR}/${assembly}/${assembly}.csproj")
    add_custom_command(
            OUTPUT "${MANAGED_DIR}/${assembly}.dll"
            COMMAND ${CMAKE_COMMAND} -E env DOTNET_CLI_TELEMETRY_OPTOUT=1 DOTNET_NOLOGO=1
                    "${DOTNET_EXECUTABLE}" build "${project}" --configuration Release --verbosity quiet
                    --output "${MANAGED_DIR}"
                    "-p:StarGenerated=${GENERATED_DIR}"
                    "-p:BaseIntermediateOutputPath=${CMAKE_BINARY_DIR}/managed/obj/${assembly}/"
            DEPENDS ${MANAGED_SOURCES} "${project}" "${CMAKE_CURRENT_SOURCE_DIR}/Directory.Build.props"
                    ${GENERATED}
            COMMENT "Building ${assembly}"
            VERBATIM
    )
    list(APPEND MANAGED_ASSEMBLIES "${MANAGED_DIR}/${assembly}.dll")
endforeach ()

if (APPLE AND CMAKE_SYSTEM_PROCESSOR STREQUAL "arm64")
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
