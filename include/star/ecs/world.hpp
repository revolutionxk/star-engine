#pragma once

#include <string>
#include <string_view>

#include <flecs.h>

#include "star/core/types.hpp"
#include "star/ecs/entity.hpp"

namespace star::ecs {
    enum class Phase {
        OnLoad,
        PreUpdate,
        OnUpdate,
        PostUpdate,
        PreRender,
    };

    class World {
      public:
        World() = default;

        World(const World&) = delete;
        World& operator=(const World&) = delete;

        Entity create(const std::string& name = {}) {
            const Entity entity = m_world.entity();
            if (!name.empty())
                entity.rename(name);
            return entity;
        }

        [[nodiscard]] Entity entity(const u64 id) const {
            return id != 0 ? Entity{m_world.entity(id)} : Entity{};
        }

        [[nodiscard]] bool owns(const Entity& entity) const {
            return entity.native().world().c_ptr() == m_world.c_ptr();
        }

        [[nodiscard]] bool is_alive(const u64 id) const {
            return id != 0 && ecs_is_alive(m_world, id);
        }

        [[nodiscard]] bool can_revive(const u64 id) const {
            if (id == 0)
                return false;
            const flecs::entity_t current = ecs_get_alive(m_world, static_cast<u32>(id));
            return current == 0 || current == id;
        }

        Entity revive(const u64 id) {
            return m_world.make_alive(id);
        }

        template<typename... Components, typename Fn>
        void each(Fn&& fn) const {
            m_world.query<Components...>().each(
                [&fn](const flecs::entity entity, Components&... components) { fn(Entity{entity}, components...); });
        }

        template<typename Component>
        [[nodiscard]] i32 count() const {
            return m_world.count<Component>();
        }

        template<typename Fn>
        void defer(Fn&& fn) {
            m_world.defer(std::forward<Fn>(fn));
        }

        template<typename... Components, typename Fn>
        void add_system(const std::string_view name, const Phase phase, Fn&& fn) {
            m_world.system<Components...>(std::string(name).c_str())
                .kind(phase_entity(phase))
                .each(std::forward<Fn>(fn));
        }

        void progress(const f32 dt) const {
            m_world.progress(dt);
        }

        void enable_explorer() {
            m_world.import<flecs::stats>();

            char address[] = "127.0.0.1";
            flecs::Rest rest{};
            rest.ipaddr = address;
            const flecs::entity_t id = m_world.component<flecs::Rest>();
            ecs_set_id(m_world, id, id, sizeof(flecs::Rest), &rest);
        }

        [[nodiscard]] flecs::world& native() noexcept {
            return m_world;
        }

        [[nodiscard]] const flecs::world& native() const noexcept {
            return m_world;
        }

      private:
        static flecs::entity_t phase_entity(const Phase phase) {
            switch (phase) {
                case Phase::OnLoad:
                    return flecs::OnLoad;
                case Phase::PreUpdate:
                    return flecs::PreUpdate;
                case Phase::PostUpdate:
                    return flecs::PostUpdate;
                case Phase::PreRender:
                    return flecs::PreStore;
                case Phase::OnUpdate:
                default:
                    return flecs::OnUpdate;
            }
        }

        flecs::world m_world;
    };
} // namespace star::ecs
