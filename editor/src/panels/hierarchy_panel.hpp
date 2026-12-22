#pragma once

#include <imgui.h>

#include "panel.hpp"
#include "star/ecs/entity.hpp"

namespace star::editor {
    class EditorWindow;

    class HierarchyPanel final : public Panel {
      public:
        explicit HierarchyPanel(EditorWindow& editor) : Panel("Hierarchy"), m_editor(editor) {}

        void on_imgui_render() override;

      private:
        void render_search_bar();
        void render_entity_list();
        void render_matches(const ecs::Entity& parent);
        void render_entity_node(const ecs::Entity& entity);
        bool render_entity_row(const ecs::Entity& entity, ImGuiTreeNodeFlags shape);
        void render_context_menu();
        void create_empty_entity();
        void create_camera_entity();

        EditorWindow& m_editor;
        ImGuiTextFilter m_filter;
    };
} // namespace star::editor
