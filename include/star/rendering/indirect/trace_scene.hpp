#pragma once

#include <memory>
#include <vector>

#include "star/math/bvh.hpp"
#include "star/math/math.hpp"

namespace star::resources {
    class MeshBvh;
} // namespace star::resources

namespace star::rendering {
    struct TraceObject {
        std::shared_ptr<const resources::MeshBvh> mesh;
        Matrix4 to_world{Matrix4::identity()};
        Matrix4 to_local{Matrix4::identity()};
        f32 radius{0.0f};
        Vector3 albedo;
        Vector3 emissive;
        bool is_two_sided{false};
    };

    struct TraceHit {
        f32 distance{0.0f};
        Vector3 normal;
        bool is_back{false};
        const TraceObject* object{nullptr};
    };

    struct TraceLight {
        Vector3 position;
        Vector3 direction;
        Vector3 color;
        f32 range{0.0f};
        f32 cone_scale{0.0f};
        f32 cone_offset{1.0f};
        bool is_directional{false};
    };

    class TraceScene {
      public:
        TraceScene(std::vector<TraceObject> objects, std::vector<TraceLight> lights);

        [[nodiscard]] bool closest(const Vector3& origin, const Vector3& direction, f32 reach, TraceHit& hit) const;
        [[nodiscard]] bool blocks(const Vector3& origin, const Vector3& direction, f32 reach) const;

        [[nodiscard]] Vector3 direct_light(const Vector3& place, const Vector3& normal, f32 random) const;

      private:
        struct Piece {
            u32 object{0};
            u32 part{0};
        };

        std::vector<TraceObject> m_objects;
        std::vector<Piece> m_pieces;
        std::vector<TraceLight> m_lights;
        math::Bvh m_tree;
    };
} // namespace star::rendering
