#pragma once

#include <unordered_map>

#include "star/ecs/raycast.hpp"
#include "star/ecs/world.hpp"
#include "star/math/math.hpp"
#include "star/physics/physics_world.hpp"

namespace star::physics {
    class PhysicsSystem {
      public:
        explicit PhysicsSystem(const Vector3& gravity = {0.0f, -9.81f, 0.0f});

        void update(ecs::World& world, f32 fixed_dt);
        void reset(ecs::World& world);

        void apply_impulse(BodyHandle body, const Vector3& impulse) const;
        void set_linear_velocity(BodyHandle body, const Vector3& velocity) const;
        [[nodiscard]] Vector3 linear_velocity(BodyHandle body) const;

        [[nodiscard]] std::optional<ecs::RaycastHit> raycast(const ecs::World& world, const Ray& ray,
                                                             f32 max_distance = DEFAULT_REACH) const;

      private:
        static constexpr f32 DEFAULT_REACH = 1000.0f;

        struct BodyState {
            u64 entity{0};
            Vector3 position{};
            Quaternion rotation{0.0f, 0.0f, 0.0f, 1.0f};
        };

        [[nodiscard]] bool owns_body(u64 entity, BodyHandle body) const;
        void remove_orphans(const flecs::world& world);
        void create_bodies(const flecs::world& world);
        void push_transforms(const flecs::world& world);
        void pull_transforms(const flecs::world& world);

        PhysicsWorld m_world;
        std::unordered_map<BodyHandle, BodyState> m_body_states;
    };
} // namespace star::physics
