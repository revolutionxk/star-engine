#pragma once

#include <string>

#include "../ui/panel.hpp"
#include "../ui/properties.hpp"

namespace star::editor {
    class EditorWindow;

    class RenderingPanel final : public Panel {
      public:
        RenderingPanel(EditorWindow& editor, PropertyInstancer& instancer, Popups& popups, ColorPicker& colors);

        [[nodiscard]] std::string view() const override {
            return "rendering";
        }

        void show_in(ui::Model& model) override;
        void update(f32 delta_time) override;

      private:
        void add_environment();

        EditorWindow& m_editor;
        PropertySheet m_sheet;
    };
} // namespace star::editor
