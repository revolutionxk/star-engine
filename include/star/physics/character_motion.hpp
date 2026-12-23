#pragma once

#include <unordered_map>

#include "star/ecs/world.hpp"
#include "star/math/math.hpp"
#include "star/physics/physics_world.hpp"

namespace star::components {
    struct CharacterController;
} // namespace star::components

namespace star::physics {
    class CharacterMotion {
      public:
        explicit CharacterMotion(PhysicsWorld& world) : m_world(world) {}

        void sync(const ecs::World& world);
        void update(const ecs::World& world, const Vector3& gravity, f32 dt);
        void blend(const ecs::World& world, f32 alpha);
        void reset();

        [[nodiscard]] BodyHandle body_of(u64 entity) const;

      private:
        struct State {
            CharacterHandle handle{NO_CHARACTER};
            CharacterDesc made_from;
            Vector3 previous;
            Vector3 current;
            Vector3 shown;
            Vector3 run;
            Vector3 velocity;
            f32 seconds_in_the_air{0.0f};
        };

        void accept_moves(const ecs::World& world);
        void move(State& state, components::CharacterController& controller, const Vector3& gravity, f32 dt);

        PhysicsWorld& m_world;
        std::unordered_map<u64, State> m_states;
    };
} // namespace star::physics
