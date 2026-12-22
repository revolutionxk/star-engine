#include "gizmo_system.hpp"

#include <cmath>
#include <memory>
#include <utility>

#include "commands/entity_commands.hpp"
#include "light_aim.hpp"
#include "star/ecs/components/transform.hpp"
#include "star/ecs/world_transform.hpp"
#include "star/math/math.hpp"
#include "star/rendering/components/light.hpp"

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

        const bool turns_light = m_operation == Operation::Rotate && is_aimed_light(entity);
        const std::type_index type = turns_light ? typeid(components::Light) : typeid(components::Transform);
        const bool is_first = !m_drag_before.has_value();
        std::any untouched = is_first ? clone_component(entity, type) : std::any{};

        const auto mode = to_imguizmo_mode(m_space);
        if (turns_light) {
            turn_light(entity, viewport, mode);
        } else {
            Matrix4 model = ecs::world_matrix(entity);
            if (ImGuizmo::Manipulate(viewport.view_matrix().data(), viewport.projection_matrix().data(),
                                     to_imguizmo_op(m_operation), mode, model.m))
                *transform = ecs::local_transform(entity, model);
        }

        const bool dragging = ImGuizmo::IsUsing();
        if (dragging && is_first) {
            m_dragged = entity;
            m_drag_before = std::move(untouched);
        } else if (!dragging && m_drag_before.has_value()) {
            stack.push(std::make_unique<SetComponentCommand>(entity, type, std::exchange(m_drag_before, {}),
                                                             clone_component(entity, type),
                                                             turns_light ? "Turn the light" : "Transform"));
        }
        return dragging;
    }

    void GizmoSystem::turn_light(const ecs::Entity& entity, const rendering::Viewport& viewport,
                                 const ImGuizmo::MODE mode) {
        const auto forward = light_direction(entity);
        const auto side = forward.cross(std::abs(forward.y) < 0.99f ? Vector3::up() : Vector3::right()).normalized();
        const auto up = side.cross(forward);
        const auto place = ecs::world_position(entity);
        Matrix4 model = Matrix4::identity();
        model[0] = {side.x, side.y, side.z, 0.0f};
        model[1] = {up.x, up.y, up.z, 0.0f};
        model[2] = {-forward.x, -forward.y, -forward.z, 0.0f};
        model[3] = {place.x, place.y, place.z, 1.0f};
        if (ImGuizmo::Manipulate(viewport.view_matrix().data(), viewport.projection_matrix().data(), ImGuizmo::ROTATE,
                                 mode, model.m))
            aim_light(entity, -Vector3{model[2].x, model[2].y, model[2].z});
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
