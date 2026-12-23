#pragma once

#include <algorithm>
#include <ranges>
#include <string>
#include <utility>
#include <vector>

#include "star/ecs/entity.hpp"

namespace star::editor {
    class Selection {
      public:
        void select(const ecs::Entity& entity) {
            select(std::vector{entity});
        }

        void select(std::vector<ecs::Entity> entities) {
            m_asset.clear();
            m_entities = std::move(entities);
        }

        void add(const std::vector<ecs::Entity>& entities) {
            m_asset.clear();
            for (const auto& entity : entities) {
                std::erase(m_entities, entity);
                m_entities.push_back(entity);
            }
        }

        void toggle(const ecs::Entity& entity) {
            m_asset.clear();
            if (std::erase(m_entities, entity) == 0)
                m_entities.push_back(entity);
        }

        void select_asset(std::string name) {
            m_entities.clear();
            m_asset = std::move(name);
        }

        void clear() {
            m_entities.clear();
            m_asset.clear();
        }

        [[nodiscard]] ecs::Entity entity() const {
            for (const auto& entity : m_entities | std::views::reverse)
                if (entity.is_valid())
                    return entity;
            return {};
        }

        [[nodiscard]] std::vector<ecs::Entity> entities() const {
            std::vector<ecs::Entity> valid;
            std::ranges::copy_if(m_entities, std::back_inserter(valid), &ecs::Entity::is_valid);
            return valid;
        }

        [[nodiscard]] std::vector<ecs::Entity> topmost() const {
            auto top = entities();
            std::erase_if(top, [this](const ecs::Entity& entity) {
                for (auto above = entity.parent(); above.is_valid(); above = above.parent())
                    if (contains(above))
                        return true;
                return false;
            });
            return top;
        }

        [[nodiscard]] bool contains(const ecs::Entity& entity) const {
            return entity.is_valid() && std::ranges::contains(m_entities, entity);
        }

        [[nodiscard]] const std::string* asset() const noexcept {
            return m_asset.empty() ? nullptr : &m_asset;
        }

      private:
        std::vector<ecs::Entity> m_entities;
        std::string m_asset;
    };
} // namespace star::editor
