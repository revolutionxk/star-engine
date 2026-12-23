#pragma once

#include <unordered_map>
#include <vector>

#include "star/core/handle.hpp"
#include "star/ecs/entity.hpp"
#include "star/math/math.hpp"
#include "star/physics/ragdolls.hpp"
#include "star/resources/mesh/mesh.hpp"

namespace star::ecs {
    class World;
} // namespace star::ecs

namespace star::rendering {
    class DebugRenderer;
} // namespace star::rendering

namespace star::resources {
    class ResourceManager;
} // namespace star::resources

namespace star::runtime {
    class ColliderView {
      public:
        void draw_all(const ecs::World& world, const resources::ResourceManager& resources,
                      rendering::DebugRenderer& debug);
        void draw(const ecs::Entity& entity, const resources::ResourceManager& resources,
                  rendering::DebugRenderer& debug);

      private:
        struct Hull {
            resources::Mesh shape;
            std::vector<u32> outline;
        };

        void draw_part(const physics::ColliderDesc& part, const Matrix4& body, bool is_exact, const Color4& color,
                       const resources::ResourceManager& resources, rendering::DebugRenderer& debug);

        void draw_ragdoll(const ecs::Entity& entity, const resources::ResourceManager& resources,
                          rendering::DebugRenderer& debug);

        std::unordered_map<Handle<resources::Mesh>, Hull> m_hulls;
        std::unordered_map<Handle<resources::Rig>, physics::RagdollPlan> m_ragdolls;
    };
} // namespace star::runtime
