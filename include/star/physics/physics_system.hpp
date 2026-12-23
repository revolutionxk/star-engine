#pragma once

#include <unordered_map>
#include <vector>

#include "star/ecs/raycast.hpp"
#include "star/ecs/world.hpp"
#include "star/math/math.hpp"
#include "star/physics/character_motion.hpp"
#include "star/physics/physics_world.hpp"

namespace star::physics {
    class PhysicsSystem {
      public:
        explicit PhysicsSystem(const Vector3& gravity = {0.0f, -9.81f, 0.0f});

        void update(ecs::World& world, f32 fixed_dt);
        void settle(ecs::World& world);
        void blend(ecs::World& world, f32 alpha);
        void reset(ecs::World& world);

        [[nodiscard]] BodyHandle body_of(const ecs::Entity& entity);

        [[nodiscard]] const PhysicsWorld& bodies() const noexcept {
            return m_world;
        }

        [[nodiscard]] std::vector<Contact> take_contacts() {
            return m_world.take_contacts();
        }

        [[nodiscard]] std::optional<ecs::RaycastHit> raycast(const ecs::World& world, const Ray& ray,
                                                             f32 max_distance = DEFAULT_REACH,
                                                             const ecs::Entity& ignored = {}) const;

      private:
        static constexpr f32 DEFAULT_REACH = 1000.0f;

        struct Pose {
            Vector3 position{};
            Quaternion rotation{0.0f, 0.0f, 0.0f, 1.0f};

            [[nodiscard]] static Pose of(const flecs::entity& entity);
            [[nodiscard]] bool is_exactly(const Pose& other) const noexcept;
        };

        struct BodyState {
            u64 entity{0};
            BodyDesc made_from;
            Pose previous;
            Pose current;
            Pose shown;
        };

        [[nodiscard]] bool owns_body(u64 entity, BodyHandle body) const;
        void sync_bodies(const flecs::world& world);
        void create_body(const flecs::entity& entity);
        void accept_moves(const flecs::world& world, bool are_smooth);
        void show(const flecs::world& world, f32 alpha);

        Vector3 m_gravity;
        PhysicsWorld m_world;
        CharacterMotion m_characters{m_world};
        std::unordered_map<BodyHandle, BodyState> m_body_states;
    };
} // namespace star::physics
