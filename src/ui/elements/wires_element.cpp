#include "wires_element.hpp"

#include <algorithm>
#include <array>
#include <cmath>

#include <RmlUi/Core/ComputedValues.h>
#include <RmlUi/Core/Mesh.h>
#include <RmlUi/Core/MeshUtilities.h>
#include <RmlUi/Core/RenderManager.h>

#include "star/ui/dom.hpp"

namespace star::ui {
    constexpr f32 SOFT_EDGE = 1.0f;
    constexpr int CURVE_STEPS = 28;
    constexpr f32 SMALLEST_BEND = 30.0f;
    constexpr f32 LARGEST_BEND = 140.0f;
    constexpr f32 ARROW_LENGTH = 5.0f;
    constexpr f32 ARROW_WIDTH = 3.4f;

    using Color = Rml::ColourbPremultiplied;

    static Color mix(const Color& a, const Color& b, const f32 amount) {
        const auto channel = [amount](const Rml::byte from, const Rml::byte to) {
            return static_cast<Rml::byte>(
                std::lround(static_cast<f32>(from) + (static_cast<f32>(to) - static_cast<f32>(from)) * amount));
        };
        return {channel(a.red, b.red), channel(a.green, b.green), channel(a.blue, b.blue), channel(a.alpha, b.alpha)};
    }

    static std::vector<Vector2> curve(const Wire& wire, const f32 scale) {
        const f32 bend =
            std::clamp(std::abs(wire.to.x - wire.from.x) * 0.5f, SMALLEST_BEND * scale, LARGEST_BEND * scale);
        const Vector2 a = wire.from, b = a + Vector2{bend, 0.0f}, d = wire.to, c = d - Vector2{bend, 0.0f};
        std::vector<Vector2> points;
        for (int i = 0; i <= CURVE_STEPS; ++i) {
            const f32 t = static_cast<f32>(i) / CURVE_STEPS;
            const f32 u = 1.0f - t;
            points.push_back(a * (u * u * u) + b * (3.0f * u * u * t) + c * (3.0f * u * t * t) + d * (t * t * t));
        }
        return points;
    }

    static void add_line(Rml::Mesh& mesh, const std::vector<Vector2>& points, const f32 width, const Color& color) {
        const Color clear{0, 0, 0, 0};
        const f32 inner = std::max(width * 0.5f - SOFT_EDGE * 0.5f, 0.1f);
        const std::array edges{std::pair{-inner - SOFT_EDGE, clear}, std::pair{-inner, color}, std::pair{inner, color},
                               std::pair{inner + SOFT_EDGE, clear}};
        const auto first = static_cast<int>(mesh.vertices.size());
        for (std::size_t i = 0; i < points.size(); ++i) {
            const Vector2 way = points[std::min(i + 1, points.size() - 1)] - points[i > 0 ? i - 1 : 0];
            const f32 length = std::max(way.length(), 1e-4f);
            const Vector2 side{-way.y / length, way.x / length};
            for (const auto& [offset, tint] : edges)
                mesh.vertices.push_back({{points[i].x + side.x * offset, points[i].y + side.y * offset}, tint, {}});
        }
        for (int i = 0; i + 1 < static_cast<int>(points.size()); ++i)
            for (int edge = 0; edge < 3; ++edge) {
                const int corner = first + i * 4 + edge;
                for (const int index : {corner, corner + 1, corner + 4, corner + 1, corner + 5, corner + 4})
                    mesh.indices.push_back(index);
            }
    }

    static void add_arrow_head(Rml::Mesh& mesh, const Wire& wire, const f32 scale, const Color& color) {
        const Vector2 way = wire.to - wire.from;
        const f32 length = way.length();
        if (length < 1.0f)
            return;
        const Vector2 ahead = way * (1.0f / length);
        const Vector2 side{-ahead.y, ahead.x};
        const Vector2 middle = (wire.from + wire.to) * 0.5f;
        const f32 size = std::max(wire.width, 1.5f * scale);
        const Vector2 tip = middle + ahead * (ARROW_LENGTH * size * 0.5f);
        const Vector2 back = middle - ahead * (ARROW_LENGTH * size * 0.5f);
        const auto first = static_cast<int>(mesh.vertices.size());
        for (const auto& corner :
             {tip, back + side * (ARROW_WIDTH * size * 0.5f), back - side * (ARROW_WIDTH * size * 0.5f)})
            mesh.vertices.push_back({{corner.x, corner.y}, color, {}});
        for (int i = 0; i < 3; ++i)
            mesh.indices.push_back(first + i);
    }

    static void add_grid(Rml::Mesh& mesh, const WireGrid& grid, const Rml::Vector2f& size, const Color& color,
                         const f32 dot) {
        const auto start = [&grid](const f32 origin) {
            return std::fmod(std::fmod(origin, grid.step) + grid.step, grid.step);
        };
        for (f32 y = start(grid.origin.y); y < size.y; y += grid.step)
            for (f32 x = start(grid.origin.x); x < size.x; x += grid.step)
                Rml::MeshUtilities::GenerateQuad(mesh, {std::round(x), std::round(y)}, {dot, dot}, color);
    }

    void WiresElement::show(std::vector<Wire> wires, const WireGrid& grid) {
        if (wires == m_wires && grid == m_grid)
            return;
        m_wires = std::move(wires);
        m_grid = grid;
        m_is_stale = true;
    }

    void WiresElement::OnResize() {
        Element::OnResize();
        m_is_stale = true;
    }

    void WiresElement::OnPropertyChange(const Rml::PropertyIdSet& changed) {
        Element::OnPropertyChange(changed);
        m_is_stale = true;
    }

    void WiresElement::draw() {
        const auto& style = GetComputedValues();
        const auto usual = style.color().ToPremultiplied();
        const auto picked = style.border_top_color().ToPremultiplied();
        const auto glowing = style.border_right_color().ToPremultiplied();
        const f32 scale = scale_of(*this);

        Rml::Mesh mesh;
        if (m_grid.step > 0.0f)
            add_grid(mesh, m_grid, GetBox().GetSize(), style.border_bottom_color().ToPremultiplied(),
                     std::max(std::round(scale), 1.0f));
        for (const auto& wire : m_wires) {
            const auto color = wire.is_picked ? picked : mix(usual, glowing, std::clamp(wire.glow, 0.0f, 1.0f));
            const bool is_arrow = wire.shape == Wire::Shape::Arrow;
            add_line(mesh, is_arrow ? std::vector{wire.from, wire.to} : curve(wire, scale), wire.width, color);
            if (is_arrow)
                add_arrow_head(mesh, wire, scale, color);
        }
        m_geometry = GetRenderManager()->MakeGeometry(std::move(mesh));
    }

    void WiresElement::OnRender() {
        if (std::exchange(m_is_stale, false))
            draw();
        if (m_geometry)
            m_geometry.Render(GetAbsoluteOffset(Rml::BoxArea::Content));
    }

    void show_wires(Rml::Element& element, std::vector<Wire> wires, const WireGrid& grid) {
        if (auto* shown = dynamic_cast<WiresElement*>(&element))
            shown->show(std::move(wires), grid);
    }
} // namespace star::ui
