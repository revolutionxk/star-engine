#pragma once

#include <string>

#include "component_inspector.hpp"
#include "panel.hpp"

namespace star::editor {
    class EditorWindow;

    class InspectorPanel final : public Panel {
      public:
        explicit InspectorPanel(EditorWindow& editor) : Panel("Inspector"), m_editor(editor), m_components(editor) {}

        void on_imgui_render() override;

      private:
        void render_entity(const ecs::Entity& entity);
        void render_entity_header(const ecs::Entity& entity) const;
        void render_material(const std::string& name) const;
        static void render_empty_state();

        EditorWindow& m_editor;
        ComponentInspector m_components;
    };
} // namespace star::editor
