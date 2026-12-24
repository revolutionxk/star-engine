cmake_minimum_required(VERSION 3.29)

if (STAR_PHONE)
    set(MANAGED_DIR "${STAR_HOST_BUILD}/managed/output")
    include(runtime.cmake)
    return()
endif ()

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

include(runtime.cmake)
