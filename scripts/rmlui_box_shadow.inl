
static CornerSizes FitCorners(CornerSizes corners, Vector2f size)
{
	float scale = 1.f;
	const auto Limit = [&scale](float room, float wanted) {
		if (wanted > room && wanted > 0.f)
			scale = Math::Min(scale, room / wanted);
	};
	Limit(size.x, corners[0] + corners[1]);
	Limit(size.y, corners[1] + corners[2]);
	Limit(size.x, corners[2] + corners[3]);
	Limit(size.y, corners[3] + corners[0]);
	for (float& corner : corners)
		corner *= scale;
	return corners;
}

static float SpreadCorner(float corner, float spread, bool inset)
{
	if (inset)
		return Math::Max(corner - spread, 0.f);
	if (corner >= spread)
		return Math::Max(corner + spread, 0.f);
	const float missing = 1.f - corner / spread;
	return corner + spread * (1.f - missing * missing * missing);
}

static Vector4f ToVector(const CornerSizes& corners)
{
	return {corners[0], corners[1], corners[2], corners[3]};
}

static Vector4f ToVector(Vector2f position, Vector2f size)
{
	const Vector2f half = size * 0.5f;
	return {position.x + half.x, position.y + half.y, half.x, half.y};
}

void ElementBackgroundBorder::GenerateShadows(Element* element, RenderManager& render_manager, float opacity)
{
	const Property* property = element->GetStyle()->GetLocalPropertyWithResolvedVariables(PropertyId::BoxShadow);
	if (!property || property->value.GetType() != Variant::BOXSHADOWLIST)
		return;

	const BoxShadowList& list = property->value.GetReference<BoxShadowList>();
	for (int i = 0; i < element->GetNumBoxes(); i++)
	{
		for (auto it = list.rbegin(); it != list.rend(); ++it)
		{
			const bool inset = it->inset;
			const float sigma = 0.5f * element->ResolveLength(it->blur_radius);
			const float spread = element->ResolveLength(it->spread_distance);
			const Vector2f shift = {element->ResolveLength(it->offset_x), element->ResolveLength(it->offset_y)};

			const RenderBox outer = element->GetRenderBox(BoxArea::Border, i);
			const RenderBox edge = inset ? element->GetRenderBox(BoxArea::Padding, i) : outer;
			const EdgeSizes widths = edge.GetBorderWidths();
			const Vector2f edge_position = edge.GetBorderOffset() + edge.GetFillOffset();
			const Vector2f edge_size = edge.GetFillSize();

			CornerSizes edge_corners = FitCorners(outer.GetBorderRadius(), outer.GetFillSize());
			for (size_t corner = 0; corner < 4; corner++)
				edge_corners[corner] = Math::Max(edge_corners[corner] - Math::Max(widths[corner], widths[(corner + 3) % 4]), 0.f);

			const float grown = inset ? -spread : spread;
			const Vector2f box_position = edge_position + shift - Vector2f(grown);
			const Vector2f box_size = Math::Max(edge_size + Vector2f(2.f * grown), Vector2f(0.f));
			CornerSizes box_corners;
			for (size_t corner = 0; corner < 4; corner++)
				box_corners[corner] = SpreadCorner(edge_corners[corner], spread, inset);
			box_corners = FitCorners(box_corners, box_size);

			const float reach = Math::RoundUp(3.f * sigma) + 1.f;
			const Vector2f quad_position = inset ? edge_position : box_position - Vector2f(reach);
			const Vector2f quad_size = inset ? edge_size : box_size + Vector2f(2.f * reach);

			ColourbPremultiplied color = it->color;
			for (byte* channel : {&color.red, &color.green, &color.blue, &color.alpha})
				*channel = byte(float(*channel) * opacity);

			Mesh mesh;
			MeshUtilities::GenerateQuad(mesh, quad_position, quad_size, color, quad_position, quad_position + quad_size);

			Shadow shadow;
			shadow.inset = inset;
			shadow.geometry = render_manager.MakeGeometry(std::move(mesh));
			shadow.shader = render_manager.CompileShader("box-shadow",
				Dictionary{
					{"box", Variant(ToVector(box_position, box_size))},
					{"corners", Variant(ToVector(box_corners))},
					{"edge", Variant(ToVector(edge_position, edge_size))},
					{"edge_corners", Variant(ToVector(edge_corners))},
					{"sigma", Variant(sigma)},
					{"inset", Variant(inset)},
				});
			shadows.push_back(std::move(shadow));
		}
	}
}
