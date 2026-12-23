#pragma once

#include <string>

#include "star/core/types.hpp"
#include "star/ui/model.hpp"

namespace star::editor {
    class EditorWindow;
    class Popups;

    class OpeningSheet {
      public:
        OpeningSheet(ui::Model& model, EditorWindow& editor, Popups& popups);

        void update(f32 delta_time);

      private:
        EditorWindow& m_editor;
        Popups& m_popups;
        bool m_is_open{false};
        f32 m_waited{0.0f};

        ui::Value<std::string> m_title;
        ui::Value<std::string> m_detail;
        ui::Value<std::string> m_count;
        ui::Value<f32> m_fraction{0.0f};
    };
} // namespace star::editor
