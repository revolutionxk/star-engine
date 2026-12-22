#include "gizmo_system.hpp"

#include <memory>
#include <typeindex>
#include <utility>

#include "commands/entity_commands.hpp"
#include "star/ecs/components/transform.hpp"
#include "star/ecs/world_transform.hpp"
#include "star/math/math.hpp"

namespace star::editor {
    bool GizmoSystem::manipulate(const ecs::Entity& entity, const ImVec2& image_pos, const ImVec2& image_size,
                                 const rendering::Viewport& viewport, CommandStack& stack) {
        if (m_dragged != entity) {
            m_dragged = {};
            m_drag_before.reset();
        }

        auto* transform = entity.is_valid() ? entity.get_mut<components::Transform>() : nullptr;
        if (!transform || image_size.x <= 0.0f || image_size.y <= 0.0f)
            return false;

        ImGuizmo::SetOrthographic(false);
        ImGuizmo::SetDrawlist(ImGui::GetWindowDrawList());
        ImGuizmo::SetRect(image_pos.x, image_pos.y, image_size.x, image_size.y);

        const std::type_index type{typeid(components::Transform)};
        const components::Transform untouched = *transform;

        Matrix4 model = ecs::world_matrix(entity);
        const f32 steps[3]{m_step, m_step, m_step};
        if (ImGuizmo::Manipulate(viewport.view_matrix().data(), viewport.projection_matrix().data(),
                                 to_imguizmo_op(m_operation), to_imguizmo_mode(m_space), model.m, nullptr,
                                 m_step > 0.0f ? steps : nullptr))
            *transform = ecs::local_transform(entity, model);

        const bool dragging = ImGuizmo::IsUsing();
        if (dragging && !m_drag_before.has_value()) {
            m_dragged = entity;
            m_drag_before = untouched;
        } else if (!dragging && m_drag_before.has_value()) {
            stack.push(std::make_unique<SetComponentCommand>(entity, type, std::exchange(m_drag_before, {}),
                                                             clone_component(entity, type), "Transform"));
        }
        return dragging;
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
