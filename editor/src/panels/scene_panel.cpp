#include "scene_panel.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

#include <imgui.h>

#include "../core/icon_registry.hpp"
#include "../core/visuals.hpp"
#include "../editor_window.hpp"
#include "star/ecs/components/camera.hpp"
#include "star/ecs/components/transform.hpp"
#include "star/ecs/world_transform.hpp"
#include "star/rendering/components/light.hpp"
#include "star/rendering/passes/picking_pass.hpp"
#include "star/scene/scene.hpp"

namespace star::editor {
    constexpr f32 MARKER_HALF = 11.0f;
    constexpr ImVec4 CAMERA_COLOR{0.56f, 0.69f, 1.0f, 1.0f};
    constexpr ImVec4 LIGHT_COLOR{1.0f, 0.88f, 0.56f, 1.0f};
    constexpr ImVec4 SELECTED_COLOR{1.0f, 0.70f, 0.25f, 1.0f};
    constexpr std::array TOOLS{GizmoSystem::Operation::Translate, GizmoSystem::Operation::Rotate,
                               GizmoSystem::Operation::Scale};

    ScenePanel::ScenePanel(EditorWindow& editor, rendering::PickingPass& picking)
        : ViewportPanel("Scene", "axis-3d", editor.device()), m_editor(editor), m_picking(picking) {}

    void ScenePanel::show_in(ui::Model& model) {
        model.show("state", m_state);
        model.show("tool", m_tool);
        model.show("uses_world", m_uses_world);
        model.on("use", [this](const int tool) { m_gizmo.set_operation(TOOLS[static_cast<std::size_t>(tool)]); });
        model.on("toggle_space",
                 [this] { m_gizmo.set_space(*m_uses_world ? GizmoSystem::Space::Local : GizmoSystem::Space::World); });
    }

    void ScenePanel::update(const f32 delta_time) {
        ViewportPanel::update(delta_time);
        m_state = name_of(m_editor.play_state());
        m_tool = static_cast<int>(std::ranges::find(TOOLS, m_gizmo.operation()) - TOOLS.begin());
        m_uses_world = m_gizmo.space() == GizmoSystem::Space::World;
    }

    void ScenePanel::draw(const bool can_interact) {
        draw_image();
        const ImVec2 position = ImGui::GetItemRectMin();
        const ImVec2 size = ImGui::GetItemRectSize();
        m_sun.update(m_editor.scene().world(), viewport(), position, size,
                     can_interact && !GizmoSystem::is_over() && !GizmoSystem::is_using(), m_editor.commands());
        ImGui::BeginDisabled((!can_interact && !GizmoSystem::is_using()) || m_sun.is_dragging());
        m_gizmo.manipulate(m_editor.selection().entity(), position, size, viewport(), m_editor.commands());
        ImGui::EndDisabled();

        const auto marker = draw_markers();
        if (m_sun.is_over() && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
            m_editor.selection().select(m_sun.sun());
            return;
        }
        if (!can_interact || GizmoSystem::is_over() || GizmoSystem::is_using() || ImGui::GetIO().KeyAlt ||
            !ImGui::IsMouseClicked(ImGuiMouseButton_Left))
            return;
        if (marker.is_valid())
            m_editor.selection().select(marker);
        else
            pick_under_mouse();
    }

    ecs::Entity ScenePanel::draw_markers() const {
        const ImVec2 origin = ImGui::GetItemRectMin();
        const ImVec2 size = ImGui::GetItemRectSize();
        const ImVec2 mouse = ImGui::GetMousePos();
        const Matrix4 view_proj = viewport().cur_view_proj();
        const auto selected = m_editor.selection().entity();
        ecs::Entity under_mouse;
        f32 nearest = std::numeric_limits<f32>::max();

        const auto draw = [&](const ecs::Entity& entity, const ImVec4& color) {
            const Vector3 place = ecs::world_position(entity);
            const Vector4 clip = view_proj * Vector4{place.x, place.y, place.z, 1.0f};
            if (clip.w <= 1e-4f || std::abs(clip.x) > clip.w * 1.1f || std::abs(clip.y) > clip.w * 1.1f)
                return;
            const f32 x = origin.x + (clip.x / clip.w * 0.5f + 0.5f) * size.x;
            const f32 y = origin.y + (0.5f - clip.y / clip.w * 0.5f) * size.y;
            ImGui::GetWindowDrawList()->AddImage(
                m_editor.icons().icon(visual_of(entity).icon), {x - MARKER_HALF, y - MARKER_HALF},
                {x + MARKER_HALF, y + MARKER_HALF}, {0, 0}, {1, 1},
                ImGui::ColorConvertFloat4ToU32(entity == selected ? SELECTED_COLOR : color));

            const f32 away = std::max(std::abs(mouse.x - x), std::abs(mouse.y - y));
            if (away <= MARKER_HALF && away < nearest) {
                nearest = away;
                under_mouse = entity;
            }
        };

        const auto& world = m_editor.scene().world();
        world.each<const components::Camera, const components::Transform>(
            [&](const ecs::Entity& entity, const auto&, const auto&) { draw(entity, CAMERA_COLOR); });
        world.each<const components::Light, const components::Transform>(
            [&](const ecs::Entity& entity, const auto&, const auto&) { draw(entity, LIGHT_COLOR); });
        return under_mouse;
    }

    void ScenePanel::pick_under_mouse() const {
        const ImVec2 origin = ImGui::GetItemRectMin();
        const ImVec2 size = ImGui::GetItemRectSize();
        const ImVec2 mouse = ImGui::GetMousePos();
        const f32 u = (mouse.x - origin.x) / size.x;
        const f32 v = (mouse.y - origin.y) / size.y;
        if (u >= 0.0f && u < 1.0f && v >= 0.0f && v < 1.0f)
            m_picking.request(static_cast<u32>(u * static_cast<f32>(viewport().width())),
                              static_cast<u32>(v * static_cast<f32>(viewport().height())));
    }
} // namespace star::editor
