#pragma once

#include <unordered_map>
#include <vector>

#include "star/core/handle.hpp"
#include "star/ecs/entity.hpp"
#include "star/scene/components/grass.hpp"
#include "star/scene/components/terrain.hpp"

namespace star::rendering {
    struct RenderableSnapshot;
} // namespace star::rendering

namespace star::resources {
    struct Material;
    struct Mesh;
    class ResourceManager;
} // namespace star::resources

namespace star::scene {
    class TerrainMeshes {
      public:
        void begin() noexcept;
        void add(const ecs::Entity& entity, const components::Terrain& terrain, const components::Grass* grass,
                 const Vector3& place, resources::ResourceManager& resources,
                 std::vector<rendering::RenderableSnapshot>& out);
        void end(resources::ResourceManager& resources);

      private:
        struct Patch {
            Handle<resources::Mesh> mesh;
            u32 revision{0};
        };

        struct Ground {
            Handle<resources::Terrain> terrain;
            f32 size{0.0f};
            f32 height{0.0f};
            std::vector<Patch> patches;
            Handle<resources::Material> material;
            bool is_present{false};
        };

        static void dress(const components::Terrain& terrain, const components::Grass* grass,
                          resources::Material& material, const resources::ResourceManager& resources);
        static void forget(Ground& ground, resources::ResourceManager& resources);

        std::unordered_map<u64, Ground> m_grounds;
    };
} // namespace star::scene
