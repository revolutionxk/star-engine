#include "project_sheet.hpp"

#include "../editor_window.hpp"
#include "popups.hpp"

namespace star::editor {
    ProjectSheet::ProjectSheet(ui::Model& model, EditorWindow& editor, Popups& popups)
        : m_editor(editor), m_popups(popups), m_folder(ProjectManager::default_projects_dir().string()) {
        model.show("name", m_name);
        model.show("folder", m_folder);
        model.show("recent", m_recent);
        model.on("create", [this] {
            if (!m_name->empty())
                finish(m_editor.create_project(*m_folder, *m_name));
        });
        model.on("open", [this](const int index) {
            finish(m_editor.open_project(m_editor.projects().recent()[static_cast<std::size_t>(index)]));
        });
        model.on("choose_folder", [this] { m_editor.open_file_dialog(FileRequest::NewProjectFolder); });
        model.on("browse", [this] { m_editor.open_file_dialog(FileRequest::Project); });
    }

    void ProjectSheet::open() {
        if (m_is_open)
            return;
        m_is_open = true;
        std::vector<Recent> recent;
        for (const auto& root : m_editor.projects().recent())
            recent.push_back({.name = root.filename().string(), .where = root.parent_path().string()});
        m_recent = std::move(recent);
        m_popups.open_sheet("projects", m_editor.projects().active() != nullptr, [this] { m_is_open = false; });
    }

    void ProjectSheet::set_folder(const std::filesystem::path& folder) {
        m_folder = folder.string();
    }

    void ProjectSheet::finish(const bool succeeded) {
        if (succeeded)
            m_popups.close_all();
    }

    void ProjectSheet::update() {
        if (!m_editor.projects().active())
            open();
    }
} // namespace star::editor
