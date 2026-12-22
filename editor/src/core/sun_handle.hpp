#pragma once

#include <any>

#include <imgui.h>

#include "commands/command_stack.hpp"
#include "star/ecs/entity.hpp"
#include "star/math/math.hpp"

namespace star::ecs {
    class World;
} // namespace star::ecs

namespace star::rendering {
    class Viewport;
} // namespace star::rendering

namespace star::editor {
    class SunHandle {
      public:
        void update(const ecs::World& world, const rendering::Viewport& viewport, const ImVec2& position,
                    const ImVec2& size, bool can_interact, CommandStack& commands);

        [[nodiscard]] bool is_dragging() const noexcept {
            return m_before.has_value();
        }

        [[nodiscard]] bool is_over() const noexcept {
            return m_is_over;
        }

        [[nodiscard]] const ecs::Entity& sun() const noexcept {
            return m_sun;
        }

      private:
        void draw(const ImVec2& center, f32 delta_time);

        ecs::Entity m_sun;
        std::any m_before;
        ImVec2 m_grab_offset{};
        f32 m_glow{0.0f};
        bool m_is_over{false};
    };
} // namespace star::editor
