#include "curve_fields.hpp"

#include <algorithm>
#include <cmath>
#include <utility>

#include <spdlog/fmt/fmt.h>

#include "color_picker.hpp"
#include "popups.hpp"
#include "star/ui/plot.hpp"

namespace star::editor {
    constexpr std::size_t PLOT_POINTS = 64;
    constexpr std::size_t MOST_COLORS = 24;
    constexpr f32 ROOM_ABOVE = 1.15f;

    static std::string percent(const f32 share) {
        return fmt::format("{:.2f}%", share * 100.0f);
    }

    CurveField::CurveField(Rml::Element& parent, Popups& popups, const std::string& label, Binding<Curve> binding,
                           Edit edit)
        : m_binding(std::move(binding)), m_edit(std::move(edit)), m_root(ui::append(parent, "div", "curve")),
          m_value((ui::append(ui::append(m_root, "div", "head"), "div", "name", label),
                   ui::append(*m_root.GetFirstChild(), "div", "value"))),
          m_more(ui::append(*m_root.GetFirstChild(), "div", "tool")), m_board(ui::append(m_root, "div", "board")),
          m_plot(ui::append(m_board, "plot")) {
        ui::append(m_more, "svg").SetAttribute("src", "/icons/ellipsis.svg");
        m_more.SetAttribute("tip", "Ready-made shapes");
        ui::on(m_more, "click", [this, &popups](Rml::Event&) { open_shapes(popups); });
        m_board.SetAttribute("tip", "Double-click to add a point, and right-click a point to remove it");
        ui::on(m_board, "dblclick", [this](Rml::Event& event) { add_key(place_of(event)); });
        refresh();
    }

    Vector2 CurveField::place_of(const Rml::Event& event) const {
        const auto place = ui::mouse_of(event) - ui::origin_of(m_board);
        const auto size = ui::size_of(m_board);
        return {std::clamp(place.x / size.x, 0.0f, 1.0f), std::clamp(1.0f - place.y / size.y, 0.0f, 2.0f) * m_top};
    }

    void CurveField::take(Curve curve) {
        m_edit.begin();
        m_binding.set(curve);
        m_edit.commit();
    }

    void CurveField::open_shapes(Popups& popups) {
        const auto shape = [this](const char* name, std::vector<Curve::Key> keys) {
            return MenuItem{.label = name, .action = [this, keys = std::move(keys)] { take({keys}); }};
        };
        const auto origin = ui::origin_of(m_more);
        popups.open_menu({origin.x, origin.y + ui::size_of(m_more).y + 3.0f * ui::scale_of(m_more)},
                         {shape("The same all along", {{0.0f, 1.0f}, {1.0f, 1.0f}}),
                          shape("Grows", {{0.0f, 0.0f}, {1.0f, 1.0f}}), shape("Shrinks", {{0.0f, 1.0f}, {1.0f, 0.0f}}),
                          shape("Grows fast", {{0.0f, 0.0f}, {0.2f, 0.75f}, {1.0f, 1.0f}}),
                          shape("Grows and shrinks", {{0.0f, 0.0f}, {0.35f, 1.0f}, {1.0f, 0.0f}}),
                          shape("Pops", {{0.0f, 0.0f}, {0.12f, 1.35f}, {0.25f, 1.0f}, {1.0f, 0.9f}})});
    }

    void CurveField::add_key(const Vector2& place) {
        auto curve = m_binding.get();
        const auto after = std::ranges::upper_bound(curve.keys, place.x, {}, &Curve::Key::time);
        curve.keys.insert(after, {place.x, place.y});
        take(std::move(curve));
    }

    void CurveField::move_key(const std::size_t index, const Vector2& place) {
        auto curve = m_binding.get();
        if (index >= curve.keys.size())
            return;
        const f32 low = index > 0 ? curve.keys[index - 1].time + 0.005f : 0.0f;
        const f32 high = index + 1 < curve.keys.size() ? curve.keys[index + 1].time - 0.005f : 1.0f;
        curve.keys[index] = {std::clamp(place.x, low, std::max(low, high)), place.y};
        m_binding.set(curve);
        ui::set_text(m_value, fmt::format("{:.2f}", place.y));
    }

    void CurveField::add_handle(const std::size_t index) {
        auto& handle = ui::append(m_board, "div", "handle");
        ui::on(handle, "dragstart", [this](Rml::Event&) {
            m_is_dragging = true;
            m_edit.begin();
        });
        ui::on(handle, "drag", [this, index](Rml::Event& event) { move_key(index, place_of(event)); });
        ui::on(handle, "dragend", [this](Rml::Event&) {
            m_is_dragging = false;
            m_shown.reset();
            ui::set_text(m_value, "");
            m_edit.commit();
        });
        ui::on(handle, "dblclick", [](Rml::Event& event) { event.StopPropagation(); });
        ui::on(handle, "mousedown", [this, index](Rml::Event& event) {
            auto curve = m_binding.get();
            if (event.GetParameter("button", 0) != ui::RIGHT_BUTTON || curve.keys.size() <= 1)
                return;
            curve.keys.erase(curve.keys.begin() + static_cast<std::ptrdiff_t>(index));
            take(std::move(curve));
        });
        m_handles.push_back(&handle);
    }

    void CurveField::refresh() {
        const auto curve = m_binding.get();
        m_root.SetClass("mixed", m_binding.differs());
        if (m_shown == curve)
            return;
        m_shown = curve;
        if (!m_is_dragging) {
            f32 most = 0.0f;
            for (const auto& key : curve.keys)
                most = std::max(most, key.value);
            m_top = std::max(most, 1.0f) * ROOM_ABOVE;
        }
        std::vector<Vector2> points;
        for (std::size_t i = 0; i < PLOT_POINTS; ++i) {
            const f32 time = static_cast<f32>(i) / static_cast<f32>(PLOT_POINTS - 1);
            points.push_back({time, std::clamp(curve.at(time) / m_top, 0.0f, 1.0f)});
        }
        ui::show_plot(m_plot, std::move(points));
        if (m_handles.size() != curve.keys.size()) {
            for (auto* handle : std::exchange(m_handles, {}))
                handle->GetParentNode()->RemoveChild(handle);
            for (std::size_t i = 0; i < curve.keys.size(); ++i)
                add_handle(i);
        }
        for (std::size_t i = 0; i < curve.keys.size(); ++i) {
            m_handles[i]->SetProperty("left", percent(curve.keys[i].time));
            m_handles[i]->SetProperty("top", percent(1.0f - std::clamp(curve.keys[i].value / m_top, 0.0f, 1.0f)));
        }
    }

    GradientField::GradientField(Rml::Element& parent, ColorPicker& colors, const std::string& label,
                                 Binding<Gradient> binding, Edit edit)
        : m_colors(colors), m_binding(std::move(binding)), m_edit(std::move(edit)),
          m_root(ui::append(parent, "div", "gradient")),
          m_bar((ui::append(ui::append(m_root, "div", "head"), "div", "name", label),
                 ui::append(ui::append(m_root, "div", "bar"), "div", "colors"))),
          m_track(ui::append(m_root, "div", "track")) {
        m_root.SetAttribute("tip", "Click below the bar to add a color, and right-click a color to remove it");
        ui::on(m_track, "click", [this](Rml::Event& event) {
            if (event.GetTargetElement() == &m_track)
                add_stop(time_of(event));
        });
        refresh();
    }

    f32 GradientField::time_of(const Rml::Event& event) const {
        const auto place = ui::mouse_of(event) - ui::origin_of(m_track);
        return std::clamp(place.x / ui::size_of(m_track).x, 0.0f, 1.0f);
    }

    void GradientField::add_stop(const f32 time) {
        auto gradient = m_binding.get();
        const auto color = gradient.at(time);
        const auto after = std::ranges::upper_bound(gradient.stops, time, {}, &Gradient::Stop::time);
        const auto index = static_cast<std::size_t>(after - gradient.stops.begin());
        gradient.stops.insert(after, {time, color});
        m_edit.begin();
        m_binding.set(gradient);
        m_edit.commit();
        refresh();
        open_color(index);
    }

    void GradientField::move_stop(const std::size_t index, const f32 time) {
        auto gradient = m_binding.get();
        if (index >= gradient.stops.size())
            return;
        const f32 low = index > 0 ? gradient.stops[index - 1].time : 0.0f;
        const f32 high = index + 1 < gradient.stops.size() ? gradient.stops[index + 1].time : 1.0f;
        gradient.stops[index].time = std::clamp(time, low, high);
        m_binding.set(gradient);
    }

    void GradientField::open_color(const std::size_t index) {
        if (index >= m_handles.size())
            return;
        auto& handle = *m_handles[index];
        const auto origin = ui::origin_of(handle);
        m_edit.begin();
        m_colors.open({origin.x, origin.y + ui::size_of(handle).y + 4.0f * ui::scale_of(handle)},
                      {.get =
                           [this, index] {
                               const auto gradient = m_binding.get();
                               return index < gradient.stops.size() ? gradient.stops[index].color : Vector4{};
                           },
                       .set =
                           [this, index](const Vector4& color) {
                               auto gradient = m_binding.get();
                               if (index < gradient.stops.size())
                                   gradient.stops[index].color = color;
                               m_binding.set(gradient);
                           }},
                      true, m_edit.commit);
    }

    void GradientField::add_handle(const std::size_t index) {
        auto& handle = ui::append(m_track, "div", "handle");
        ui::on(handle, "dragstart", [this](Rml::Event&) {
            m_was_dragged = true;
            m_edit.begin();
        });
        ui::on(handle, "drag", [this, index](Rml::Event& event) { move_stop(index, time_of(event)); });
        ui::on(handle, "dragend", [this](Rml::Event&) { m_edit.commit(); });
        ui::on(handle, "click", [this, index](Rml::Event& event) {
            event.StopPropagation();
            if (!std::exchange(m_was_dragged, false))
                open_color(index);
        });
        ui::on(handle, "mousedown", [this, index](Rml::Event& event) {
            m_was_dragged = false;
            auto gradient = m_binding.get();
            if (event.GetParameter("button", 0) != ui::RIGHT_BUTTON || gradient.stops.size() <= 1)
                return;
            gradient.stops.erase(gradient.stops.begin() + static_cast<std::ptrdiff_t>(index));
            m_edit.begin();
            m_binding.set(gradient);
            m_edit.commit();
        });
        m_handles.push_back(&handle);
    }

    void GradientField::refresh() {
        const auto gradient = m_binding.get();
        m_root.SetClass("mixed", m_binding.differs());
        if (m_shown == gradient)
            return;
        m_shown = gradient;
        std::string colors = "linear-gradient(90deg";
        for (std::size_t i = 0; i < std::min(gradient.stops.size(), MOST_COLORS); ++i)
            colors += ", " + ui::css_color(gradient.stops[i].color) + " " + percent(gradient.stops[i].time);
        if (gradient.stops.size() == 1)
            colors += ", " + ui::css_color(gradient.stops.front().color) + " 100%";
        m_bar.SetProperty("background-image", colors + ")");
        if (m_handles.size() != gradient.stops.size()) {
            for (auto* handle : std::exchange(m_handles, {}))
                handle->GetParentNode()->RemoveChild(handle);
            for (std::size_t i = 0; i < gradient.stops.size(); ++i)
                add_handle(i);
        }
        for (std::size_t i = 0; i < gradient.stops.size(); ++i) {
            const auto& [time, color] = gradient.stops[i];
            m_handles[i]->SetProperty("left", percent(time));
            m_handles[i]->SetProperty("background-color", ui::css_color({color.x, color.y, color.z, 1.0f}));
        }
    }
} // namespace star::editor
