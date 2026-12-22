#pragma once

#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <flecs.h>

#include "star/core/types.hpp"
#include "star/ecs/names.hpp"

namespace star::ecs {
    class Entity {
      public:
        Entity() = default;

        Entity(const flecs::entity entity) noexcept : m_entity(entity) {}

        template<typename T>
        const Entity& set(T value) const {
            m_entity.set<T>(std::move(value));
            return *this;
        }

        template<typename T>
        const Entity& add() const {
            m_entity.add<T>();
            return *this;
        }

        template<typename T>
        const Entity& remove() const {
            m_entity.remove<T>();
            return *this;
        }

        template<typename T>
        [[nodiscard]] const T* get() const {
            return m_entity.try_get<T>();
        }

        template<typename T>
        [[nodiscard]] T* get_mut() const {
            return m_entity.try_get_mut<T>();
        }

        template<typename T>
        [[nodiscard]] bool has() const {
            return m_entity.has<T>();
        }

        [[nodiscard]] std::string_view name() const {
            return m_entity.name().c_str();
        }

        void rename(const std::string& name) const {
            if (name.empty())
                m_entity.set_name(nullptr);
            else
                m_entity.set_name(unique_child_name(m_entity.world(), parent().id(), name, id()).c_str());
        }

        [[nodiscard]] Entity parent() const {
            return m_entity.parent();
        }

        [[nodiscard]] bool is_name_taken(const std::string& name) const {
            return name_taken(m_entity.world(), parent().id(), name, id());
        }

        const Entity& child_of(const Entity& parent) const {
            return child_of(parent, std::string{name()});
        }

        const Entity& child_of(const Entity& parent, const std::string& name) const {
            reparent(m_entity, parent.id(), name);
            return *this;
        }

        [[nodiscard]] bool has_children() const {
            return m_entity.world().count(flecs::ChildOf, m_entity) > 0;
        }

        [[nodiscard]] std::vector<Entity> children() const {
            std::vector<Entity> entities;
            m_entity.children([&entities](const flecs::entity child) { entities.emplace_back(child); });
            return entities;
        }

        void destroy() const {
            m_entity.destruct();
        }

        [[nodiscard]] u64 id() const noexcept {
            return m_entity.id();
        }

        [[nodiscard]] bool is_valid() const {
            return m_entity.is_valid();
        }

        explicit operator bool() const {
            return is_valid();
        }

        [[nodiscard]] bool operator==(const Entity& other) const noexcept {
            return m_entity == other.m_entity;
        }

        [[nodiscard]] flecs::entity native() const noexcept {
            return m_entity;
        }

      private:
        flecs::entity m_entity;
    };
} // namespace star::ecs
