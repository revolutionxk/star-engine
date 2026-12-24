set(PICTURES_TARGET "star_engine_pictures")
set(SHOWCASE "${CMAKE_SOURCE_DIR}/samples/showcase")

add_executable(${PICTURES_TARGET} main.cpp picture.cpp picture.hpp)
set_target_properties(${PICTURES_TARGET} PROPERTIES
    CXX_STANDARD 23
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF
)
target_link_libraries(${PICTURES_TARGET} PRIVATE ${PROJECT_NAME} stb)

if (WIN32)
    set(REFERENCES "${CMAKE_CURRENT_SOURCE_DIR}/references/direct3d11")
else ()
    set(REFERENCES "${CMAKE_CURRENT_SOURCE_DIR}/references/metal")
endif ()

set(SCENES
    "Physics/Water"
    "Rendering/Cornell Box"
    "Rendering/Decals"
    "Rendering/Effects"
    "Rendering/Image Zones"
    "Rendering/Lens"
    "Rendering/Light Shafts"
    "Rendering/Lights"
    "Rendering/Materials"
    "Rendering/Reflections"
    "Rendering/Shadows"
    "Rendering/Sky"
    "Rendering/Studio"
    "Rendering/Terrain"
)
foreach (SCENE IN LISTS SCENES)
    get_filename_component(NAME "${SCENE}" NAME)
    add_test(NAME "Picture: ${NAME}" COMMAND ${PICTURES_TARGET}
        "${SHOWCASE}" "${SCENE}" "${REFERENCES}/${NAME}.jpg" "${CMAKE_BINARY_DIR}/pictures")
    set_tests_properties("Picture: ${NAME}" PROPERTIES LABELS pictures TIMEOUT 900)
    list(APPEND KEEP COMMAND ${PICTURES_TARGET}
        "${SHOWCASE}" "${SCENE}" "${REFERENCES}/${NAME}.jpg" "${CMAKE_BINARY_DIR}/pictures" --keep)
endforeach ()

add_custom_target(keep_pictures ${KEEP} VERBATIM)
