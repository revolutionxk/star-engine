function(patch FILE FROM TO)
    file(READ "${FILE}" SOURCE)
    string(REPLACE "${FROM}" "${TO}" PATCHED "${SOURCE}")
    if (NOT PATCHED STREQUAL SOURCE)
        file(WRITE "${FILE}" "${PATCHED}")
    endif ()
endfunction()

patch("Source/Core/DataViewDefault.cpp"
        "DataViewFor::DataViewFor(Element* element) : DataView(element, 0) {}"
        "DataViewFor::DataViewFor(Element* element) : DataView(element, -1) {}")
patch("Source/Core/RenderManager.cpp"
        "		new_region = new_region.Intersect(Rectanglei::FromSize(viewport_dimensions));\n\n"
        "")
patch("Source/Core/ElementText.cpp"
        "	if (!scissor_region.Valid())\n		scissor_region = Rectanglei::FromSize(render_manager.GetViewport());\n\n	if (!GetTransformState() || !GetTransformState()->GetTransform())\n"
        "\n	if (scissor_region.Valid() && (!GetTransformState() || !GetTransformState()->GetTransform()))\n")
