#pragma once

#include <unordered_map>
#include <vector>

#include "star/core/handle.hpp"
#include "star/ecs/entity.hpp"
#include "star/math/math.hpp"

namespace star::components {
    struct Water;
} // namespace star::components

namespace star::rendering {
    struct WaterSnapshot;
} // namespace star::rendering

namespace star::resources {
    struct Material;
    struct Mesh;
    class ResourceManager;
} // namespace star::resources

namespace star::scene {
    class WaterSurfaces {
      public:
        void begin() noexcept;
        void add(const ecs::Entity& entity, const components::Water& water, const Vector3& place,
                 resources::ResourceManager& resources, std::vector<rendering::WaterSnapshot>& out);
        void end(resources::ResourceManager& resources);

      private:
        struct Surface {
            Handle<resources::Material> material;
            bool is_present{false};
        };

        std::unordered_map<u64, Surface> m_surfaces;
        Handle<resources::Mesh> m_grid;
    };
} // namespace star::scene
