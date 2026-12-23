#include "plot_element.hpp"

#include <array>
#include <utility>

#include <RmlUi/Core/ComputedValues.h>
#include <RmlUi/Core/Mesh.h>
#include <RmlUi/Core/PropertyIdSet.h>
#include <RmlUi/Core/RenderManager.h>

#include "star/ui/dom.hpp"

namespace star::ui {
    constexpr f32 THICKNESS = 1.6f;
    constexpr f32 FILL = 0.16f;

    void show_plot(Rml::Element& plot, std::vector<Vector2> points) {
        if (auto* shown = dynamic_cast<PlotElement*>(&plot))
            shown->show(std::move(points));
    }

    void PlotElement::show(std::vector<Vector2> points) {
        m_points = std::move(points);
        m_is_stale = true;
    }

    void PlotElement::OnResize() {
        Element::OnResize();
        m_is_stale = true;
    }

    void PlotElement::OnPropertyChange(const Rml::PropertyIdSet& changed) {
        Element::OnPropertyChange(changed);
        m_is_stale |= changed.Contains(Rml::PropertyId::Color) || changed.Contains(Rml::PropertyId::Opacity);
    }

    static void add_quad(Rml::Mesh& mesh, const std::array<Rml::Vector2f, 4>& corners,
                         const Rml::ColourbPremultiplied color) {
        const auto first = static_cast<int>(mesh.vertices.size());
        for (const auto& corner : corners)
            mesh.vertices.push_back({corner, color, {}});
        for (const int index : {0, 1, 2, 0, 2, 3})
            mesh.indices.push_back(first + index);
    }

    void PlotElement::draw() {
        const auto size = GetBox().GetSize();
        const auto& style = GetComputedValues();
        const auto line = style.color().ToPremultiplied(style.opacity());
        const auto fill = style.color().ToPremultiplied(style.opacity() * FILL);
        const f32 half = THICKNESS * scale_of(*this) * 0.5f;

        Rml::Mesh mesh;
        for (std::size_t i = 1; i < m_points.size(); ++i) {
            const Rml::Vector2f from{m_points[i - 1].x * size.x, (1.0f - m_points[i - 1].y) * size.y};
            const Rml::Vector2f to{m_points[i].x * size.x, (1.0f - m_points[i].y) * size.y};
            const auto way = (to - from).Normalise();
            const Rml::Vector2f side{-way.y * half, way.x * half};
            add_quad(mesh, {from, to, {to.x, size.y}, {from.x, size.y}}, fill);
            add_quad(mesh, {from - side, to - side, to + side, from + side}, line);
        }
        m_geometry = GetRenderManager()->MakeGeometry(std::move(mesh));
    }

    void PlotElement::OnRender() {
        if (std::exchange(m_is_stale, false))
            draw();
        m_geometry.Render(GetAbsoluteOffset(Rml::BoxArea::Content));
    }
} // namespace star::ui
