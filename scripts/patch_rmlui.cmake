include("${CMAKE_CURRENT_LIST_DIR}/patch_file.cmake")

find_package(Git REQUIRED QUIET)
execute_process(COMMAND "${GIT_EXECUTABLE}" checkout --quiet -- Source Include COMMAND_ERROR_IS_FATAL ANY)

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

file(READ "${CMAKE_CURRENT_LIST_DIR}/rmlui_box_shadow.inl" BOX_SHADOW)
patch("Source/Core/ElementBackgroundBorder.h"
        "#include \"../../Include/RmlUi/Core/CallbackTexture.h\"\n"
        "#include \"../../Include/RmlUi/Core/CallbackTexture.h\"\n#include \"../../Include/RmlUi/Core/CompiledFilterShader.h\"\n")
patch("Source/Core/ElementBackgroundBorder.h"
        "	void GenerateGeometry(Element* element);\n"
        "	struct Shadow {
		Geometry geometry;
		CompiledShader shader;
		bool inset = false;
	};

	void GenerateGeometry(Element* element);
	void GenerateShadows(Element* element, RenderManager& render_manager, float opacity);
	void RenderShadows(Vector2f offset, bool inset);

	Vector<Shadow> shadows;\n")
patch("Source/Core/ElementBackgroundBorder.cpp"
        "#include \"BoxShadowCache.h\"\n#include \"GeometryBoxShadow.h\"\n"
        "#include \"ElementStyle.h\"\n")
patch("Source/Core/ElementBackgroundBorder.cpp"
        "	if (Background* shadow = GetBackground(BackgroundType::BoxShadowAndBackgroundBorder))
	{
		const Vector2f offset = element->GetAbsoluteOffset(BoxArea::Border);
		shadow->box_shadow_and_background_border->geometry.Render(offset, shadow->box_shadow_and_background_border->texture);
	}
	else if (Background* background = GetBackground(BackgroundType::BackgroundBorder))
	{
		const Vector2f offset = element->GetAbsoluteOffset(BoxArea::Border);
		background->geometry.Render(offset);
	}
}
"
        "	if (Background* background = GetBackground(BackgroundType::BackgroundBorder))
	{
		const Vector2f offset = element->GetAbsoluteOffset(BoxArea::Border);
		RenderShadows(offset, false);
		background->geometry.Render(offset);
		RenderShadows(offset, true);
	}
}

void ElementBackgroundBorder::RenderShadows(Vector2f offset, bool inset)
{
	for (const Shadow& shadow : shadows)
	{
		if (shadow.inset == inset)
			shadow.geometry.Render(offset, {}, shadow.shader);
	}
}
${BOX_SHADOW}")
patch("Source/Core/ElementBackgroundBorder.cpp"
        "	const bool has_box_shadow = computed.has_box_shadow();

	if (has_box_shadow)
	{
		// The box shadow geometry also includes the element's background and border, thus we can skip the normal background generation.
		EraseBackground(BackgroundType::BackgroundBorder);
		Background& shadow_background = GetOrCreateBackground(BackgroundType::BoxShadowAndBackgroundBorder);
		shadow_background.box_shadow_and_background_border = BoxShadowCache::GetHandle(element, computed);
		return;
	}

	EraseBackground(BackgroundType::BoxShadowAndBackgroundBorder);

	const float opacity = computed.opacity();
"
        "	const float opacity = computed.opacity();
	shadows.clear();
	if (computed.has_box_shadow())
		GenerateShadows(element, *render_manager, opacity);

")
patch("Source/Core/ElementAnimation.cpp"
        "Unit::KEYWORD | Unit::DECORATOR | Unit::FILTER);"
        "Unit::KEYWORD | Unit::DECORATOR | Unit::FILTER |
			Unit::BOXSHADOWLIST);")
patch("Source/Core/ElementAnimation.cpp"
        "	// Fall back to discrete interpolation for incompatible units.
	return p_discrete;
}

enum class PrepareTransformResult"
        "	if (p0.unit == Unit::BOXSHADOWLIST && p1.unit == Unit::BOXSHADOWLIST)
	{
		const auto& shadows0 = p0.value.GetReference<BoxShadowList>();
		const auto& shadows1 = p1.value.GetReference<BoxShadowList>();
		const auto shadow_or_blank = [](const BoxShadowList& list, size_t i, const BoxShadowList& other) {
			if (i < list.size())
				return list[i];
			const NumericValue zero(0.f, Unit::PX);
			return BoxShadow{ColourbPremultiplied(0, 0), zero, zero, zero, zero, other[i].inset};
		};

		BoxShadowList result(Math::Max(shadows0.size(), shadows1.size()));
		for (size_t i = 0; i < result.size(); i++)
		{
			const BoxShadow from = shadow_or_blank(shadows0, i, shadows1);
			const BoxShadow to = shadow_or_blank(shadows1, i, shadows0);
			if (from.inset != to.inset)
				return p_discrete;
			result[i].inset = from.inset;
			result[i].color = InterpolateColour(from.color.ToNonPremultiplied(), to.color.ToNonPremultiplied(), alpha).ToPremultiplied();
			result[i].offset_x = InterpolateNumericValue(from.offset_x, to.offset_x, alpha, element, nullptr);
			result[i].offset_y = InterpolateNumericValue(from.offset_y, to.offset_y, alpha, element, nullptr);
			result[i].blur_radius = InterpolateNumericValue(from.blur_radius, to.blur_radius, alpha, element, nullptr);
			result[i].spread_distance = InterpolateNumericValue(from.spread_distance, to.spread_distance, alpha, element, nullptr);
		}
		return Property{std::move(result), Unit::BOXSHADOWLIST};
	}

	// Fall back to discrete interpolation for incompatible units.
	return p_discrete;
}

enum class PrepareTransformResult")
patch("Source/Core/ElementAnimation.cpp"
        "		float f0 = element.ResolveLength(v0);
		float f1 = element.ResolveLength(v0);
"
        "		float f0 = element.ResolveLength(v0);
		float f1 = element.ResolveLength(v1);
")
patch("Include/RmlUi/Core/SystemInterface.h"
        "	/// Deactivate keyboard (for touchscreen devices).
	virtual void DeactivateKeyboard();
"
        "	/// Deactivate keyboard (for touchscreen devices).
	virtual void DeactivateKeyboard();

	virtual void TranslateStyleSheet(String& source, const String& path);
")
patch("Source/Core/SystemInterface.cpp"
        "void SystemInterface::DeactivateKeyboard() {}
"
        "void SystemInterface::DeactivateKeyboard() {}

void SystemInterface::TranslateStyleSheet(String& /*source*/, const String& /*path*/) {}
")
patch("Source/Core/StyleSheetContainer.cpp"
        "	StyleSheetParser parser;
	bool result = parser.Parse(media_blocks, stream, begin_line_number);
"
        "	String source;
	stream->Read(source, stream->Length());
	GetSystemInterface()->TranslateStyleSheet(source, stream->GetSourceURL().GetPathedFileName());
	StreamMemory translated(reinterpret_cast<const byte*>(source.data()), source.size());
	translated.SetSourceURL(stream->GetSourceURL());

	StyleSheetParser parser;
	bool result = parser.Parse(media_blocks, &translated, begin_line_number);
")
patch("Source/Core/StyleSheetContainer.cpp"
        "#include \"../../Include/RmlUi/Core/Profiling.h\"\n#include \"../../Include/RmlUi/Core/PropertyDictionary.h\"\n"
        "#include \"../../Include/RmlUi/Core/Core.h\"\n#include \"../../Include/RmlUi/Core/Profiling.h\"\n#include \"../../Include/RmlUi/Core/PropertyDictionary.h\"\n#include \"../../Include/RmlUi/Core/StreamMemory.h\"\n#include \"../../Include/RmlUi/Core/SystemInterface.h\"\n")
