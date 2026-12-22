#pragma once

#include <string>
#include <utility>
#include <variant>

#include "star/ecs/entity.hpp"

namespace star::editor {
    class Selection {
      public:
        void select(const ecs::Entity& entity) {
            m_selected = entity;
        }

        void select_material(std::string name) {
            m_selected = std::move(name);
        }

        void clear() {
            m_selected = {};
        }

        [[nodiscard]] ecs::Entity entity() const {
            const auto* entity = std::get_if<ecs::Entity>(&m_selected);
            return entity && entity->is_valid() ? *entity : ecs::Entity{};
        }

        [[nodiscard]] const std::string* material() const noexcept {
            return std::get_if<std::string>(&m_selected);
        }

      private:
        std::variant<std::monostate, ecs::Entity, std::string> m_selected;
    };
} // namespace star::editor
