#pragma once

#include <any>

// clang-format off
#include <imgui.h>
#include <ImGuizmo.h>
// clang-format on

#include "commands/command_stack.hpp"
#include "star/ecs/entity.hpp"
#include "star/rendering/viewport.hpp"

namespace star::editor {
    class GizmoSystem {
      public:
        enum class Operation {
            Translate,
            Rotate,
            Scale
        };
        enum class Space {
            World,
            Local
        };

        void set_operation(const Operation op) noexcept {
            m_operation = op;
        }

        void set_space(const Space s) noexcept {
            m_space = s;
        }

        void set_step(const f32 step) noexcept {
            m_step = step;
        }

        [[nodiscard]] Operation operation() const noexcept {
            return m_operation;
        }

        [[nodiscard]] Space space() const noexcept {
            return m_space;
        }

        [[nodiscard]] static bool is_using() noexcept {
            return ImGuizmo::IsUsing();
        }

        [[nodiscard]] static bool is_over() noexcept {
            return ImGuizmo::IsOver();
        }

        bool manipulate(const ecs::Entity& entity, const ImVec2& image_pos, const ImVec2& image_size,
                        const rendering::Viewport& viewport, CommandStack& stack);

      private:
        static ImGuizmo::OPERATION to_imguizmo_op(Operation op);
        static ImGuizmo::MODE to_imguizmo_mode(Space s);

        ecs::Entity m_dragged;
        Operation m_operation = Operation::Translate;
        Space m_space = Space::World;
        std::any m_drag_before;
        f32 m_step{0.0f};
    };
} // namespace star::editor
