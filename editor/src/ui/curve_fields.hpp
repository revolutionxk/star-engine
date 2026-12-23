#pragma once

#include <optional>
#include <string>
#include <vector>

#include "fields.hpp"

namespace star::editor {
    class CurveField final : public Field {
      public:
        CurveField(Rml::Element& parent, Popups& popups, const std::string& label, Binding<Curve> binding, Edit edit);

        void refresh() override;

      private:
        void open_shapes(Popups& popups);
        void take(Curve curve);
        void add_handle(std::size_t index);
        void add_key(const Vector2& place);
        void move_key(std::size_t index, const Vector2& place);
        [[nodiscard]] Vector2 place_of(const Rml::Event& event) const;

        Binding<Curve> m_binding;
        Edit m_edit;
        Rml::Element& m_root;
        Rml::Element& m_value;
        Rml::Element& m_more;
        Rml::Element& m_board;
        Rml::Element& m_plot;
        std::vector<Rml::Element*> m_handles;
        std::optional<Curve> m_shown;
        f32 m_top{1.0f};
        bool m_is_dragging{false};
    };

    class GradientField final : public Field {
      public:
        GradientField(Rml::Element& parent, ColorPicker& colors, const std::string& label, Binding<Gradient> binding,
                      Edit edit);

        void refresh() override;

      private:
        void add_handle(std::size_t index);
        void add_stop(f32 time);
        void move_stop(std::size_t index, f32 time);
        void open_color(std::size_t index);
        [[nodiscard]] f32 time_of(const Rml::Event& event) const;

        ColorPicker& m_colors;
        Binding<Gradient> m_binding;
        Edit m_edit;
        Rml::Element& m_root;
        Rml::Element& m_bar;
        Rml::Element& m_track;
        std::vector<Rml::Element*> m_handles;
        std::optional<Gradient> m_shown;
        bool m_was_dragged{false};
    };
} // namespace star::editor
