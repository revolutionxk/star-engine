#pragma once

#include <memory>
#include <optional>
#include <unordered_map>
#include <vector>

#include "star/ecs/world.hpp"
#include "star/math/math.hpp"
#include "star/navigation/components/navigation_area.hpp"
#include "star/navigation/nav_mesh.hpp"
#include "star/physics/physics_world.hpp"

namespace star::navigation {
    class NavigationSystem {
      public:
        void build(const ecs::World& world, const physics::PhysicsWorld& bodies);
        void follow_changes(const ecs::World& world, const physics::PhysicsWorld& bodies, f32 delta_time);
        void move_agents(const ecs::World& world, f32 delta_time);
        void reset();

        [[nodiscard]] bool is_empty() const noexcept {
            return m_areas.empty();
        }

        [[nodiscard]] std::vector<Vector3> find_path(const Vector3& from, const Vector3& to) const;
        [[nodiscard]] std::optional<Vector3> closest(const Vector3& place, f32 reach) const;
        [[nodiscard]] std::optional<Vector3> random_around(const Vector3& center, f32 radius) const;
        [[nodiscard]] std::vector<std::pair<Vector3, Vector3>> edges() const;

        [[nodiscard]] u32 revision() const noexcept {
            return m_revision;
        }

      private:
        struct Area {
            u64 entity{0};
            components::NavigationArea made_from;
            Vector3 center;
            std::unique_ptr<NavMesh> mesh;
            bool is_new{false};
        };

        struct Obstacle {
            AABB bounds;
            Vector3 position;
            Quaternion rotation;
            bool is_still{true};
            bool was_seen{true};
        };

        struct Agent {
            Area* area{nullptr};
            AgentHandle handle{NO_AGENT};
            AgentSettings made_from;
            Vector3 target;
            Vector3 place;
            bool is_going{false};
            bool was_seen{true};
        };

        void keep_areas(const ecs::World& world);
        [[nodiscard]] std::vector<AABB> changed_places(const physics::PhysicsWorld& bodies, bool is_first);
        void cook(Area& area, const std::vector<std::size_t>& tiles, const physics::PhysicsWorld& bodies);
        void forget_agents(const Area& area);
        [[nodiscard]] Area* area_at(const Vector3& place);
        [[nodiscard]] const Area* area_at(const Vector3& place) const;
        void move(const ecs::Entity& entity, Agent& agent, f32 delta_time);

        std::vector<std::unique_ptr<Area>> m_areas;
        std::unordered_map<physics::BodyHandle, Obstacle> m_obstacles;
        std::unordered_map<u64, Agent> m_agents;
        f32 m_since_checked{0.0f};
        u32 m_revision{0};
    };
} // namespace star::navigation
