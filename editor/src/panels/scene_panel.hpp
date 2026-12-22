#pragma once

#include "../core/editor_input_manager.hpp"
#include "../core/gizmo_system.hpp"
#include "panel.hpp"
#include "star/rendering/viewport.hpp"

namespace star::rendering {
    class PickingPass;
} // namespace star::rendering

namespace star::editor {
    class EditorWindow;

    class ScenePanel final : public Panel {
      public:
        ScenePanel(EditorWindow& editor, EditorInputManager& input, rendering::Viewport& viewport,
                   rendering::PickingPass& picking)
            : Panel("Scene"), m_editor(editor), m_input(input), m_viewport(viewport), m_picking(picking) {}

        void on_imgui_render() override;

      private:
        void update_focus_state(bool gizmo_consuming);
        void handle_viewport_resize() const;
        void render_scene_texture();
        void render_entity_icons();
        void render_gizmo_toolbar();
        void handle_click_pick() const;

        EditorWindow& m_editor;
        EditorInputManager& m_input;
        rendering::Viewport& m_viewport;
        rendering::PickingPass& m_picking;
        GizmoSystem m_gizmo;
        ImVec2 m_image_pos{};
        ImVec2 m_image_size{};
        bool m_hovered = false;
        bool m_icon_click_consumed = false;
    };
} // namespace star::editor
