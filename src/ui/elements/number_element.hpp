#pragma once

#include "elements.hpp"

namespace star::ui {
    class NumberElement final : public PartedElement {
      public:
        explicit NumberElement(const Rml::String& tag);

      protected:
        void OnUpdate() override;
        void OnAttributeChange(const Rml::ElementAttributes& changed) override;
        void ProcessDefaultAction(Rml::Event& event) override;

      private:
        void drag(const Rml::Event& event);
        void change_to(f32 value);
        void announce(const char* event);
        void start_typing();
        void stop_typing();
        void show_value();
        [[nodiscard]] std::string text_of(f32 value) const;

        Rml::Element& m_level;
        Rml::Element& m_tick;
        Rml::Element& m_figure;
        Rml::Element* m_input{nullptr};
        f32 m_value{0.0f};
        f32 m_dragged_value{0.0f};
        f32 m_last_x{0.0f};
        bool m_was_dragged{false};
        bool m_wants_typing{false};
        bool m_done_typing{false};
        bool m_is_stale{true};
    };
} // namespace star::ui
