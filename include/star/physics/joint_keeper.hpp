#pragma once

#include <functional>
#include <unordered_map>
#include <vector>

#include "star/ecs/world.hpp"
#include "star/physics/physics_world.hpp"

namespace star::physics {
    class JointKeeper {
      public:
        using FindBody = std::function<BodyHandle(const ecs::Entity&)>;

        explicit JointKeeper(PhysicsWorld& bodies) : m_bodies(bodies) {}

        void sync(ecs::World& world, const FindBody& find_body);
        void read(ecs::World& world, f32 dt);
        void reset();

        [[nodiscard]] std::vector<ecs::Entity> take_broken();

      private:
        struct Held {
            JointHandle joint{NO_JOINT};
            JointDesc made_from;
            BodyHandle other{INVALID_BODY};
            BodyHandle body{INVALID_BODY};
            u64 other_entity{0};
            Vector3 anchor;
            Vector3 axis;
            f32 length{0.0f};
            bool is_present{true};
        };

        void hold(const ecs::Entity& entity, const FindBody& find_body);

        PhysicsWorld& m_bodies;
        std::unordered_map<u64, Held> m_held;
        std::vector<ecs::Entity> m_broken;
    };
} // namespace star::physics
