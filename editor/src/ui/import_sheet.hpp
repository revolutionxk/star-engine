#pragma once

#include <filesystem>
#include <string>

#include "../studio/preview.hpp"
#include "star/ui/model.hpp"

namespace star::editor {
    class EditorWindow;
    class Popups;

    class ImportSheet {
      public:
        ImportSheet(ui::Model& model, EditorWindow& editor, Popups& popups);

        void open(const std::filesystem::path& file);

        void update(const f32 delta_time) {
            m_preview.update(delta_time);
        }

        void draw(const rendering::RenderContext& ctx) {
            m_preview.draw(ctx);
        }

      private:
        void import();

        EditorWindow& m_editor;
        Popups& m_popups;
        Preview m_preview;
        std::filesystem::path m_file;

        ui::Value<std::string> m_name;
        ui::Value<std::string> m_folder;
        ui::Value<bool> m_is_placed{true};
    };
} // namespace star::editor
