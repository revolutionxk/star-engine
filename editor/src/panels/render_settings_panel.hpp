#pragma once

#include "panel.hpp"

namespace star::editor {
    class EditorWindow;

    class RenderSettingsPanel final : public Panel {
      public:
        explicit RenderSettingsPanel(EditorWindow& editor) : Panel("Rendering"), m_editor(editor) {}

        void on_imgui_render() override;

      private:
        EditorWindow& m_editor;
    };
} // namespace star::editor
