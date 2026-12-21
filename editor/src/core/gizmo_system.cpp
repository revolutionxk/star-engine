#include "gizmo_system.hpp"

#include <memory>
#include <typeindex>
#include <utility>

#include "commands/entity_commands.hpp"
#include "star/ecs/world_transform.hpp"
#include "star/math/math.hpp"

namespace star::editor {
    bool GizmoSystem::draw_and_process(const ImVec2& image_pos, const ImVec2& image_size,
                                       const rendering::Viewport& vp, CommandStack& stack) {
        if (!m_entity || !m_entity->is_valid()) {
            m_dragging = false;
            m_drag_before.reset();
            return false;
        }

        auto* transform = m_entity->try_get_mut<components::Transform>();
        if (!transform || image_size.x <= 0.0f || image_size.y <= 0.0f) {
            m_dragging = false;
            m_drag_before.reset();
            return false;
        }

        ImGuizmo::SetOrthographic(false);
        ImGuizmo::SetDrawlist(ImGui::GetWindowDrawList());
        ImGuizmo::SetRect(image_pos.x, image_pos.y, image_size.x, image_size.y);

        const std::type_index type{typeid(components::Transform)};

        Matrix4 model = ecs::world_matrix(*m_entity);
        if (ImGuizmo::Manipulate(vp.view_matrix().data(), vp.projection_matrix().data(), to_imguizmo_op(m_operation),
                                 to_imguizmo_mode(m_space), model.m)) {
            *transform = ecs::local_transform(*m_entity, model);
        }

        const bool using_now = ImGuizmo::IsUsing();

        if (using_now && !m_dragging) {
            m_dragging = true;
            m_drag_before = clone_component(*m_entity, type);
        } else if (!using_now && m_dragging) {
            m_dragging = false;
            std::any after = clone_component(*m_entity, type);
            if (m_drag_before.has_value() && after.has_value())
                stack.push(std::make_unique<SetComponentCommand>(*m_entity, type, std::move(m_drag_before),
                                                                 std::move(after), "Transform"));
            m_drag_before.reset();
        }

        return using_now;
    }

    ImGuizmo::OPERATION GizmoSystem::to_imguizmo_op(const Operation op) {
        switch (op) {
            case Operation::Rotate:
                return ImGuizmo::ROTATE;
            case Operation::Scale:
                return ImGuizmo::SCALE;
            default:
                return ImGuizmo::TRANSLATE;
        }
    }

    ImGuizmo::MODE GizmoSystem::to_imguizmo_mode(const Space s) {
        return s == Space::World ? ImGuizmo::WORLD : ImGuizmo::LOCAL;
    }
} // namespace star::editor
