#include "graph_element.hpp"

#include <algorithm>

#include <RmlUi/Core/ComputedValues.h>
#include <RmlUi/Core/Geometry.h>
#include <RmlUi/Core/Mesh.h>
#include <RmlUi/Core/MeshUtilities.h>
#include <RmlUi/Core/RenderManager.h>

namespace star::ui {
    static constexpr f32 TOLERANCE = 1.05f;

    void GraphElement::OnUpdate() {
        Element::OnUpdate();
        m_values[m_next] = number("value", 0.0f);
        m_next = (m_next + 1) % SAMPLES;
    }

    void GraphElement::OnRender() {
        const auto size = GetBox().GetSize();
        const auto& style = GetComputedValues();
        const auto usual = style.color().ToPremultiplied(0.8f);
        const auto over = style.border_top_color().ToPremultiplied();
        const f32 top = std::max(number("max", 1.0f), 1e-6f);
        const f32 limit = number("limit", top);

        Rml::Mesh mesh;
        const f32 step = size.x / static_cast<f32>(SAMPLES);
        for (std::size_t i = 0; i < SAMPLES; ++i) {
            const f32 value = m_values[(m_next + i) % SAMPLES];
            const f32 height = std::clamp(value / top, 0.0f, 1.0f) * size.y;
            Rml::MeshUtilities::GenerateQuad(mesh, {static_cast<f32>(i) * step, size.y - height},
                                             {std::max(step - 1.0f, 1.0f), height},
                                             value > limit * TOLERANCE ? over : usual);
        }
        if (limit < top)
            Rml::MeshUtilities::GenerateQuad(mesh, {0.0f, size.y - limit / top * size.y}, {size.x, 1.0f},
                                             style.color().ToPremultiplied(0.35f));

        GetRenderManager()->MakeGeometry(std::move(mesh)).Render(GetAbsoluteOffset(Rml::BoxArea::Content));
    }
} // namespace star::ui
