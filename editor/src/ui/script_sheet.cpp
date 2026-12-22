#include "script_sheet.hpp"

#include <RmlUi/Core/Input.h>

#include "../editor_window.hpp"
#include "popups.hpp"

namespace star::editor {
    ScriptSheet::ScriptSheet(ui::Model& model, EditorWindow& editor, Popups& popups)
        : m_editor(editor), m_popups(popups) {
        model.show("name", m_name);
        model.on("create", [this] { create(); });
        model.on("key", [this](const int key) {
            if (key == Rml::Input::KI_RETURN || key == Rml::Input::KI_NUMPADENTER)
                create();
        });
    }

    void ScriptSheet::create() {
        if (m_name->empty())
            return;
        m_editor.create_script(*m_name, m_owner);
        m_popups.close_all();
    }

    void ScriptSheet::open(const Vector2& at, const ecs::Entity& owner) {
        m_owner = owner;
        m_name = std::string{};
        auto& view = m_popups.open_view("script", at);
        if (auto* name = view.QuerySelector("input"))
            name->Focus();
    }
} // namespace star::editor
