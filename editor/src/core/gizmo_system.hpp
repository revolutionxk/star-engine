#pragma once

#include <vector>

// clang-format off
#include <imgui.h>
#include <ImGuizmo.h>
// clang-format on

#include "commands/command_stack.hpp"
#include "star/ecs/components/transform.hpp"
#include "star/ecs/entity.hpp"
#include "star/math/math.hpp"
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

        bool manipulate(const ecs::Entity& pivot, const std::vector<ecs::Entity>& entities, const ImVec2& image_pos,
                        const ImVec2& image_size, const rendering::Viewport& viewport, CommandStack& stack);

      private:
        struct Moved {
            ecs::Entity entity;
            components::Transform before;
            Matrix4 place;
        };

        void begin(const Matrix4& pivot, const std::vector<ecs::Entity>& entities);
        void move_to(const Matrix4& pivot) const;
        void commit(CommandStack& stack);

        static ImGuizmo::OPERATION to_imguizmo_op(Operation op);
        static ImGuizmo::MODE to_imguizmo_mode(Space s);

        std::vector<Moved> m_moved;
        Matrix4 m_pivot;
        Operation m_operation = Operation::Translate;
        Space m_space = Space::World;
        f32 m_step{0.0f};
    };
} // namespace star::editor
