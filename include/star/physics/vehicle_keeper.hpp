#pragma once

#include <functional>
#include <unordered_map>
#include <vector>

#include "star/ecs/world.hpp"
#include "star/physics/physics_world.hpp"

namespace star::physics {
    class VehicleKeeper {
      public:
        using FindBody = std::function<BodyHandle(const ecs::Entity&)>;

        explicit VehicleKeeper(PhysicsWorld& bodies) : m_bodies(bodies) {}

        void sync(ecs::World& world, const FindBody& find_body);
        void drive(const ecs::World& world);
        void read(const ecs::World& world);
        void show(const ecs::World& world, f32 alpha) const;
        void reset();

      private:
        struct Place {
            Vector3 position;
            Quaternion rotation{0.0f, 0.0f, 0.0f, 1.0f};
        };

        struct Rolling {
            u64 entity{0};
            Place rest;
            Place previous;
            Place current;
        };

        struct Held {
            VehicleHandle vehicle{NO_VEHICLE};
            VehicleDesc made_from;
            BodyHandle body{INVALID_BODY};
            std::vector<Rolling> wheels;
            bool is_present{true};
        };

        void hold(const ecs::Entity& entity, BodyHandle body);

        PhysicsWorld& m_bodies;
        std::unordered_map<u64, Held> m_held;
    };
} // namespace star::physics
