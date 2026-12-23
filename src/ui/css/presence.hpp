#pragma once

#include <string_view>
#include <vector>

#include <RmlUi/Core/Plugin.h>

namespace star::ui {
    class Presence final : public Rml::Plugin {
      public:
        Presence();
        ~Presence() override;

        [[nodiscard]] static Presence* current() noexcept;

        void read(std::string_view style);
        void remove(Rml::Element& element);
        void update();

        int GetEventClasses() override {
            return EVT_ELEMENT;
        }

        void OnElementCreate(Rml::Element* element) override;
        void OnElementDestroy(Rml::Element* element) override;

      private:
        struct Leaving {
            Rml::Element* element{nullptr};
            double deadline{0.0};
        };

        std::vector<Rml::Element*> m_entering;
        std::vector<Leaving> m_leaving;
        bool m_has_intros{false};
        bool m_has_outros{false};
    };
} // namespace star::ui
