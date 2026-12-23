#pragma once

#include <optional>
#include <unordered_map>
#include <vector>

#include "star/core/handle.hpp"
#include "star/core/types.hpp"
#include "star/ecs/entity.hpp"
#include "star/math/math.hpp"

namespace star::resources {
    class ResourceManager;
    struct Mesh;
    struct Rig;
} // namespace star::resources

namespace star::scene {
    struct SkinnedMesh {
        ecs::Entity body;
        std::vector<Matrix4> joints;
        AABB bounds;

        [[nodiscard]] std::vector<Vector3> positions(const resources::Mesh& mesh) const;
    };

    class Skinning {
      public:
        [[nodiscard]] std::optional<SkinnedMesh> skin(const ecs::Entity& entity, Handle<resources::Mesh> mesh,
                                                      const resources::ResourceManager& resources);

      private:
        [[nodiscard]] const std::vector<u32>& places_of(Handle<resources::Mesh> mesh, Handle<resources::Rig> rig,
                                                        const resources::ResourceManager& resources);

        std::unordered_map<Handle<resources::Mesh>, std::unordered_map<Handle<resources::Rig>, std::vector<u32>>>
            m_places;
    };
} // namespace star::scene
