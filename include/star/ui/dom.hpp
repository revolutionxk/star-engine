#pragma once

#include <functional>
#include <string>

#include <RmlUi/Core/Element.h>
#include <RmlUi/Core/Event.h>

#include "star/math/math.hpp"

namespace star::ui {
    using EventHandler = std::function<void(Rml::Event&)>;

    inline constexpr int RIGHT_BUTTON = 1;
    inline constexpr int MIDDLE_BUTTON = 2;

    enum class Phase : u8 {
        Bubble,
        Capture
    };

    void on(Rml::Element& element, const std::string& event, EventHandler handler, Phase phase = Phase::Bubble);

    Rml::Element& append(Rml::Element& parent, const std::string& tag, const std::string& classes = {},
                         const std::string& text = {});
    Rml::Element& append_view(Rml::Element& parent, const std::string& classes, const std::string& model,
                              const std::string& file);
    void set_text(Rml::Element& element, const std::string& text);
    void clear(Rml::Element& element);
    void remove(Rml::Element& element);

    [[nodiscard]] std::string dragged(const Rml::Event& event, const std::string& attribute);
    [[nodiscard]] Vector2 mouse_of(const Rml::Event& event);
    [[nodiscard]] Vector2 origin_of(Rml::Element& element);
    [[nodiscard]] Vector2 size_of(Rml::Element& element);
    [[nodiscard]] f32 scale_of(const Rml::Element& element);

    [[nodiscard]] std::string css_color(const Vector4& color);
} // namespace star::ui
