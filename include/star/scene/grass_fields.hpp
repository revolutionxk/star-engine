#pragma once

#include <memory>
#include <unordered_map>
#include <vector>

#include "star/core/handle.hpp"
#include "star/ecs/entity.hpp"
#include "star/scene/components/grass.hpp"
#include "star/scene/components/terrain.hpp"

namespace star::rendering {
    struct GrassCell;
    struct GrassSnapshot;
} // namespace star::rendering

namespace star::resources {
    struct Material;
    struct Mesh;
    struct Texture;
    class ResourceManager;
} // namespace star::resources

namespace star::scene {
    class GrassFields {
      public:
        void begin() noexcept;
        void add(const ecs::Entity& entity, const components::Grass& grass, const components::Terrain& terrain,
                 const Vector3& place, resources::ResourceManager& resources,
                 std::vector<rendering::GrassSnapshot>& out);
        void end(resources::ResourceManager& resources);

      private:
        struct Shape {
            Handle<resources::Terrain> terrain;
            u32 revision{0};
            f32 size{0.0f};
            f32 height{0.0f};
            f32 cliffs_from{0.0f};
            f32 steepest{0.0f};
            components::GroundLayer grows_on{components::GroundLayer::Everywhere};

            [[nodiscard]] bool operator==(const Shape&) const = default;
        };

        struct Field {
            Shape shape;
            f32 cell{0.0f};
            u32 blades{0};
            u32 age{0};
            Handle<resources::Mesh> mesh;
            Handle<resources::Texture> ground;
            Handle<resources::Material> material;
            std::shared_ptr<const std::vector<rendering::GrassCell>> cells;
            bool is_present{false};
        };

        static void dress(const Field& field, const components::Grass& grass, const components::Terrain& terrain,
                          const Vector3& place, resources::ResourceManager& resources);
        static void forget(const Field& field, resources::ResourceManager& resources);

        std::unordered_map<u64, Field> m_fields;
    };
} // namespace star::scene
