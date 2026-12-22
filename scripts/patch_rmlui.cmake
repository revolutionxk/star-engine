include("${CMAKE_CURRENT_LIST_DIR}/patch_file.cmake")

patch("Source/Core/DataViewDefault.cpp"
        "DataViewFor::DataViewFor(Element* element) : DataView(element, 0) {}"
        "DataViewFor::DataViewFor(Element* element) : DataView(element, -1) {}")
patch("Source/Core/RenderManager.cpp"
        "		new_region = new_region.Intersect(Rectanglei::FromSize(viewport_dimensions));\n\n"
        "")
patch("Source/Core/ElementText.cpp"
        "	if (!scissor_region.Valid())\n		scissor_region = Rectanglei::FromSize(render_manager.GetViewport());\n\n	if (!GetTransformState() || !GetTransformState()->GetTransform())\n"
        "\n	if (scissor_region.Valid() && (!GetTransformState() || !GetTransformState()->GetTransform()))\n")
patch("Source/Core/ElementMeta.h"
        "	Style::ComputedValues computed_values;\n};"
        "	Style::ComputedValues computed_values;\n	AnimationList started_animations;\n};")
patch("Source/Core/Element.cpp"
        "		if (element_has_animations)
			stylesheet = GetStyleSheet();

"
        "		const AnimationList wanted_animations = animation_list ? *animation_list : AnimationList{};
		if (wanted_animations == meta->started_animations)
			return;

		if (element_has_animations)
			stylesheet = GetStyleSheet();
		if (stylesheet || !element_has_animations)
			meta->started_animations = wanted_animations;

")
