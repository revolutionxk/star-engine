#pragma once

#include <array>
#include <span>
#include <unordered_map>
#include <vector>

#include "star/core/handle.hpp"
#include "star/math/math.hpp"
#include "star/rendering/data_texture.hpp"
#include "star/rendering/material_property.hpp"

namespace star {
    class JobSystem;
} // namespace star

namespace star::graphics {
    class DeviceContext;
    struct Shader;
} // namespace star::graphics

namespace star::resources {
    class ResourceManager;
    struct Material;
    struct Mesh;
} // namespace star::resources

namespace star::rendering {
    struct Frustum;
    struct GrassSnapshot;
    struct RenderScene;
    struct RenderableSnapshot;
    struct ScatterSnapshot;
    struct WaterSnapshot;

    struct DrawItem {
        const resources::Mesh* mesh{nullptr};
        Handle<resources::Mesh> mesh_handle{};
        const resources::Material* material{nullptr};
        const std::vector<MaterialProperty>* parameters{nullptr};
        AABB bounds;
        bool has_bounds{false};
        bool casts_shadow{true};
        bool is_mirrored{false};
        bool can_hide_others{false};
        bool is_grass{false};
        bool is_water{false};
        f32 radius{0.0f};
        f32 scale{1.0f};
        f32 away{0.0f};
        std::array<Vector4, 3> rows{};
        u32 layer{0};
        u32 object{0};
        f32 deformation{0.0f};
        f32 deformation_before{0.0f};
    };

    class DrawList {
      public:
        explicit DrawList(graphics::Device& device);

        struct GroundDetail {
            f32 share{1.0f};
            f32 reach{1.0f};
        };

        void build(const RenderScene& scene, const resources::ResourceManager& resources, const Vector3& eye,
                   const GroundDetail& detail);

        void cull(const Frustum& frustum, JobSystem* jobs, std::vector<u32>& visible) const;

        [[nodiscard]] const DrawItem& operator[](const u32 index) const {
            return m_items[index];
        }

        [[nodiscard]] std::size_t size() const noexcept {
            return m_items.size();
        }

        [[nodiscard]] const std::vector<u64>& entities() const noexcept {
            return m_entities;
        }

        [[nodiscard]] Handle<graphics::Texture> objects() const noexcept {
            return m_objects.handle();
        }

      private:
        static constexpr u32 PARALLEL_CULL_THRESHOLD = 256;
        static constexpr u32 CULL_GRAIN = 128;
        static constexpr u32 OBJECT_TEXELS = 9;
        static constexpr u32 GRASS_TEXEL = 4;
        static constexpr u32 MOST_PUSHERS = 8;

        struct Deformation {
            std::vector<Vector4> joints;
            std::vector<Vector4> offsets;
        };

        void write_deformations(const RenderScene& scene);
        void add_scattered(const ScatterSnapshot& scattered, const resources::ResourceManager& resources,
                           const Vector3& eye, const GroundDetail& detail);
        void add_water(const WaterSnapshot& water, const resources::ResourceManager& resources);
        void press_grass(const RenderScene& scene);
        [[nodiscard]] f32 write_rows(const std::vector<Vector4>& rows);
        void write_finish(const RenderableSnapshot& renderable, const resources::Material& material);
        void add_grass(const GrassSnapshot& grass, const resources::ResourceManager& resources, const Vector3& eye,
                       const GroundDetail& detail);
        [[nodiscard]] const Matrix4& remember(const RenderableSnapshot& renderable);

        std::vector<DrawItem> m_items;
        std::vector<u64> m_entities;
        std::vector<const RenderableSnapshot*> m_deformed;
        std::vector<Vector4> m_object_data;
        DataTexture m_objects;
        std::unordered_map<u64, Matrix4> m_places;
        std::unordered_map<u64, Matrix4> m_places_before;
        std::unordered_map<u64, Deformation> m_deformations;
        std::unordered_map<u64, Deformation> m_deformations_before;
        mutable std::vector<u8> m_seen;
    };
} // namespace star::rendering
