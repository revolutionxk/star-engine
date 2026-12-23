#include "gizmo_system.hpp"

#include <memory>

#include "commands/entity_commands.hpp"
#include "star/ecs/components/transform.hpp"
#include "star/ecs/world_transform.hpp"
#include "star/math/math.hpp"

namespace star::editor {
    void GizmoSystem::begin(const Matrix4& pivot, const std::vector<ecs::Entity>& entities) {
        m_pivot = pivot;
        for (const auto& entity : entities)
            if (const auto* transform = entity.get<components::Transform>())
                m_moved.push_back({entity, *transform, ecs::world_matrix(entity)});
    }

    void GizmoSystem::move_to(const Matrix4& pivot) const {
        if (m_operation == Operation::Scale) {
            const auto grown = components::Transform::from_matrix(pivot).scale;
            const auto before = components::Transform::from_matrix(m_pivot).scale;
            for (const auto& [entity, start, place] : m_moved)
                if (auto* transform = entity.is_valid() ? entity.get_mut<components::Transform>() : nullptr)
                    transform->scale = start.scale * (grown / before);
            return;
        }
        const Matrix4 change = pivot * m_pivot.inversed();
        for (const auto& [entity, start, place] : m_moved)
            if (auto* transform = entity.is_valid() ? entity.get_mut<components::Transform>() : nullptr)
                *transform = ecs::local_transform(entity, change * place);
    }

    void GizmoSystem::commit(CommandStack& stack) {
        const auto type = reflection::id_of<components::Transform>();
        stack.group("Transform", [&] {
            for (const auto& [entity, before, place] : m_moved)
                if (entity.is_valid())
                    stack.push(std::make_unique<SetComponentCommand>(entity, type, before,
                                                                     clone_component(entity, type), "Transform"));
        });
        m_moved.clear();
    }

    bool GizmoSystem::manipulate(const ecs::Entity& pivot, const std::vector<ecs::Entity>& entities,
                                 const ImVec2& image_pos, const ImVec2& image_size, const rendering::Viewport& viewport,
                                 CommandStack& stack) {
        if (!pivot.is_valid() || !pivot.has<components::Transform>() || image_size.x <= 0.0f || image_size.y <= 0.0f) {
            m_moved.clear();
            return false;
        }

        ImGuizmo::SetOrthographic(false);
        ImGuizmo::SetDrawlist(ImGui::GetWindowDrawList());
        ImGuizmo::SetRect(image_pos.x, image_pos.y, image_size.x, image_size.y);

        const Matrix4 before = ecs::world_matrix(pivot);
        Matrix4 after = before;
        const f32 steps[3]{m_step, m_step, m_step};
        const bool is_changed = ImGuizmo::Manipulate(viewport.view_matrix().data(), viewport.projection_matrix().data(),
                                                     to_imguizmo_op(m_operation), to_imguizmo_mode(m_space), after.m,
                                                     nullptr, m_step > 0.0f ? steps : nullptr);

        const bool is_dragging = ImGuizmo::IsUsing();
        if (is_dragging && m_moved.empty())
            begin(before, entities);
        if (is_changed)
            move_to(after);
        if (!is_dragging && !m_moved.empty())
            commit(stack);
        return is_dragging;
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
