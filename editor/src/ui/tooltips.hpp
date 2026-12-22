#pragma once

#include <string>

#include "star/ui/dom.hpp"

namespace star::ui {
    class Canvas;
} // namespace star::ui

namespace star::editor {
    class Tooltips {
      public:
        Tooltips(const ui::Canvas& canvas, Rml::Element& document, Rml::Element& bubble);

        void update(f32 delta_time);

      private:
        static constexpr f32 DELAY = 0.45f;
        static constexpr f32 WARM_TIME = 0.4f;

        void point_at(Rml::Element* element);
        void show();

        const ui::Canvas& m_canvas;
        Rml::Element& m_bubble;
        Rml::Element* m_target{nullptr};
        std::string m_text;
        Vector2 m_origin{};
        Vector2 m_size{};
        f32 m_waited{0.0f};
        f32 m_cooling{0.0f};
        bool m_shown{false};
    };
} // namespace star::editor
