#pragma once

#include <utility>
#include <vector>

#include "star/navigation/navigation_system.hpp"
#include "star/physics/physics_system.hpp"

namespace star::rendering {
    class DebugRenderer;
} // namespace star::rendering

namespace star::scene {
    class Scene;
} // namespace star::scene

namespace star::runtime {
    class NavigationView {
      public:
        void follow(scene::Scene& scene, const resources::ResourceManager& resources, f32 delta_time);
        void forget();
        void draw(const navigation::NavigationSystem& navigation, rendering::DebugRenderer& debug);

        static void draw_paths(const ecs::World& world, const navigation::NavigationSystem& navigation,
                               rendering::DebugRenderer& debug);

        void draw(rendering::DebugRenderer& debug) {
            draw(m_navigation, debug);
        }

      private:
        physics::PhysicsSystem m_physics;
        navigation::NavigationSystem m_navigation;
        navigation::NavSurface m_surface;
        const navigation::NavigationSystem* m_drawn{nullptr};
        u32 m_drawn_revision{0};
        bool m_is_following{false};
    };
} // namespace star::runtime
