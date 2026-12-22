#include "star/ui/events.hpp"

#include <RmlUi/Core/EventListener.h>

namespace star::ui {
    class FunctionListener final : public Rml::EventListener {
      public:
        explicit FunctionListener(EventHandler handler) : m_handler(std::move(handler)) {}

        void ProcessEvent(Rml::Event& event) override {
            m_handler(event);
        }

        void OnDetach(Rml::Element*) override {
            delete this;
        }

      private:
        EventHandler m_handler;
    };

    void on(Rml::Element& element, const std::string& event, EventHandler handler) {
        element.AddEventListener(event, new FunctionListener{std::move(handler)});
    }
} // namespace star::ui
