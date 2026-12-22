#pragma once

#include <string>

#include "star/ecs/entity.hpp"
#include "star/ui/model.hpp"

namespace star::editor {
    class EditorWindow;
    class Popups;

    class ScriptSheet {
      public:
        ScriptSheet(ui::Model& model, EditorWindow& editor, Popups& popups);

        void open(const Vector2& at, const ecs::Entity& owner);

      private:
        void create();

        EditorWindow& m_editor;
        Popups& m_popups;
        ecs::Entity m_owner;
        ui::Value<std::string> m_name;
    };
} // namespace star::editor
