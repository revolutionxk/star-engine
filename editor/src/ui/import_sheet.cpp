#include "import_sheet.hpp"

#include "../editor_window.hpp"
#include "popups.hpp"
#include "star/project/project.hpp"

namespace star::editor {
    ImportSheet::ImportSheet(ui::Model& model, EditorWindow& editor, Popups& popups)
        : m_editor(editor), m_popups(popups), m_preview(editor, popups, "import") {
        model.show("name", m_name);
        model.show("folder", m_folder);
        model.show("is_placed", m_is_placed);
        m_preview.show_in(model);
        model.on("toggle_placed", [this] { m_is_placed = !*m_is_placed; });
        model.on("close", [this] { m_popups.close_all(); });
        model.on("import", [this] { import(); });
    }

    void ImportSheet::open(const std::filesystem::path& file) {
        m_popups.close_all();
        m_file = file;
        m_name = file.filename().string();
        m_folder = m_editor.import_folder(project::layout::MODELS);
        m_preview.show(file);
        m_popups.open_sheet("import", true, [this] { m_preview.close(); });
    }

    void ImportSheet::import() {
        const bool is_placed = *m_is_placed;
        m_popups.close_all();
        if (is_placed)
            m_editor.import_model(m_file);
        else
            m_editor.keep_model(m_file);
    }
} // namespace star::editor
