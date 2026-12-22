#pragma once

#include <functional>
#include <string>

#include <RmlUi/Core/Element.h>
#include <RmlUi/Core/Event.h>

namespace star::ui {
    using EventHandler = std::function<void(Rml::Event&)>;

    void on(Rml::Element& element, const std::string& event, EventHandler handler);
} // namespace star::ui
