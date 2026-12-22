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
patch("Source/Core/ElementStyle.cpp"
        "	if (!transition_property)
		return;
	if (transition_property->value.GetType()"
        "	Property resolved_transition;
	SmallUnorderedSet<String> transition_variables;
	std::optional<PropertyDictionary> transition_shorthands;
	transition_property = ResolveVariablesWithShorthandExpansion({sources.element, new_definition, sources.inline_properties}, PropertyId::Transition,
		transition_property, transition_shorthands, transition_variables, resolved_transition);
	if (!transition_property || transition_property->value.GetType()")
patch("Source/Core/ElementAnimation.cpp"
        "	Colourf c = Mix(c0f, c1f, alpha);\n"
        "	const float weight0 = c0f.alpha * (1.0f - alpha);
	const float weight1 = c1f.alpha * alpha;
	const float total = weight0 + weight1;
	if (total <= 0.0f)
		return Colourb(c1.red, c1.green, c1.blue, 0);
	Colourf c((c0f.red * weight0 + c1f.red * weight1) / total, (c0f.green * weight0 + c1f.green * weight1) / total,
		(c0f.blue * weight0 + c1f.blue * weight1) / total, total);
")
