#pragma once

#include <memory>
#include <unordered_map>
#include <vector>

#include "star/core/handle.hpp"
#include "star/ecs/entity.hpp"
#include "star/math/math.hpp"
#include "star/physics/physics_world.hpp"
#include "star/scene/components/scatter.hpp"

namespace star::ecs {
    class World;
} // namespace star::ecs

namespace star::resources {
    struct Material;
    struct Mesh;
    class ResourceManager;
} // namespace star::resources

namespace star::scene {
    class PrefabLibrary;

    struct ScatteredPart {
        Handle<resources::Mesh> mesh;
        Handle<resources::Material> material;
        Matrix4 place{Matrix4::identity()};
        bool cast_shadow{true};
        bool receive_shadow{true};
    };

    struct ScatteredThings {
        std::vector<ScatteredPart> parts;
        std::vector<Matrix4> places;
        std::shared_ptr<const std::vector<physics::ColliderDesc>> colliders;
    };

    class Scattering {
      public:
        [[nodiscard]] std::shared_ptr<const ScatteredThings>
        things_of(const ecs::Entity& entity, const resources::ResourceManager& resources, PrefabLibrary& prefabs);
        void forget_dead(const ecs::World& world);

      private:
        struct Origin {
            components::Scatter scatter;
            ecs::Entity prefab;
            Handle<resources::Terrain> terrain;
            u32 revision{0};
            Vector3 offset;
            f32 size{0.0f};
            f32 height{0.0f};
            f32 cliffs_from{0.0f};

            [[nodiscard]] bool operator==(const Origin&) const = default;
        };

        struct Known {
            Origin origin;
            u32 age{0};
            std::shared_ptr<const ScatteredThings> things;
        };

        std::unordered_map<u64, Known> m_known;
    };

    [[nodiscard]] ecs::Entity terrain_of(const ecs::Entity& entity);
} // namespace star::scene
