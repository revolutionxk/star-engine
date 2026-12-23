#include "star/ui/dom.hpp"

#include <algorithm>
#include <cmath>

#include <RmlUi/Core/Context.h>
#include <RmlUi/Core/Core.h>
#include <RmlUi/Core/ElementDocument.h>
#include <RmlUi/Core/EventListener.h>
#include <RmlUi/Core/Factory.h>
#include <RmlUi/Core/FileInterface.h>
#include <RmlUi/Core/StringUtilities.h>
#include <spdlog/fmt/fmt.h>

#include "css/presence.hpp"
#include "star/core/logger.hpp"

namespace star::ui {
    class FunctionListener final : public Rml::EventListener {
      public:
        explicit FunctionListener(EventHandler handler) : m_handler(std::move(handler)) {}

        void ProcessEvent(Rml::Event& event) override {
            const auto handler = m_handler;
            handler(event);
        }

        void OnDetach(Rml::Element*) override {
            delete this;
        }

      private:
        EventHandler m_handler;
    };

    void on(Rml::Element& element, const std::string& event, EventHandler handler, const Phase phase) {
        element.AddEventListener(event, new FunctionListener{std::move(handler)}, phase == Phase::Capture);
    }

    Rml::Element& append(Rml::Element& parent, const std::string& tag, const std::string& classes,
                         const std::string& text) {
        auto created = parent.GetOwnerDocument()->CreateElement(tag);
        if (!classes.empty())
            created->SetClassNames(classes);
        auto& element = *parent.AppendChild(std::move(created));
        if (!text.empty())
            set_text(element, text);
        return element;
    }

    Rml::Element& append_view(Rml::Element& parent, const std::string& classes, const std::string& model,
                              const std::string& file) {
        Rml::XMLAttributes attributes;
        attributes["class"] = classes;
        attributes["data-model"] = model;
        auto& view = *parent.AppendChild(Rml::Factory::InstanceElement(&parent, "*", "div", attributes));
        std::string source;
        if (Rml::GetFileInterface()->LoadFile(file, source))
            view.SetInnerRML(source);
        else
            STAR_LOG_ERROR(LogCategory::Ui, "The view '{}' does not exist", file);
        return view;
    }

    void set_text(Rml::Element& element, const std::string& text) {
        element.SetInnerRML(Rml::StringUtilities::EncodeRml(text));
    }

    void clear(Rml::Element& element) {
        while (auto* child = element.GetFirstChild())
            element.RemoveChild(child);
    }

    void remove(Rml::Element& element) {
        if (auto* presence = Presence::current())
            presence->remove(element);
    }

    std::string dragged(const Rml::Event& event, const std::string& attribute) {
        const auto* element = static_cast<Rml::Element*>(event.GetParameter<void*>("drag_element", nullptr));
        return element ? element->GetAttribute<Rml::String>(attribute, {}) : std::string{};
    }

    Vector2 mouse_of(const Rml::Event& event) {
        return {event.GetParameter("mouse_x", 0.0f), event.GetParameter("mouse_y", 0.0f)};
    }

    Vector2 origin_of(Rml::Element& element) {
        const auto offset = element.GetAbsoluteOffset(Rml::BoxArea::Border);
        return {offset.x, offset.y};
    }

    Vector2 size_of(Rml::Element& element) {
        return {element.GetOffsetWidth(), element.GetOffsetHeight()};
    }

    f32 scale_of(const Rml::Element& element) {
        return element.GetContext()->GetDensityIndependentPixelRatio();
    }

    std::string css_color(const Vector4& color) {
        const auto channel = [](const f32 value) {
            return static_cast<int>(std::lround(std::clamp(value, 0.0f, 1.0f) * 255.0f));
        };
        return fmt::format("#{:02x}{:02x}{:02x}{:02x}", channel(color.x), channel(color.y), channel(color.z),
                           channel(color.w));
    }
} // namespace star::ui
