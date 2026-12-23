#pragma once
#include <functional>
#include <optional>
#include <vector>

#include "star/core/handle.hpp"
#include "star/core/types.hpp"
#include "star/graphics/device_context.hpp"
#include "star/math/math.hpp"
#include "star/rendering/frustum.hpp"

namespace star::graphics {
    struct Buffer;
    struct PipelineState;
    struct Shader;
} // namespace star::graphics

namespace star::resources {
    struct Mesh;
    class ResourceManager;
} // namespace star::resources

namespace star::rendering {
    struct DebugVertex {
        float x, y, z;
        u32 color;
    };

    static_assert(sizeof(DebugVertex) == 16);

    struct DebugGrid {
        f32 cell{1.0f};
        f32 cells_per_major_line{10.0f};
        f32 reach{160.0f};
        Color4 color{0.62f, 0.63f, 0.66f, 0.55f};
    };

    enum class DebugLayer : u8 {
        InScene,
        SeenThrough,
        OnTop
    };

    class DebugRenderer {
      public:
        explicit DebugRenderer(resources::ResourceManager& resources);
        ~DebugRenderer() = default;

        DebugRenderer(const DebugRenderer&) = delete;
        DebugRenderer& operator=(const DebugRenderer&) = delete;

        void use_layer(const DebugLayer layer) noexcept {
            m_layer = layer;
        }

        void use_fill(const f32 opacity) noexcept {
            m_fill = opacity;
        }

        void draw_line(Vector3 from, Vector3 to, Color4 color = {1, 1, 1, 1});

        void draw_face(Vector3 a, Vector3 b, Vector3 c, Color4 color = {1, 1, 1, 1});

        void draw_ray(Vector3 origin, Vector3 direction, f32 length = 1.0f, Color4 color = {1, 1, 1, 1});

        void draw_aabb(const AABB& aabb, Color4 color = {1, 1, 1, 1});

        void draw_box(Vector3 center, Vector3 half_extents, Quaternion rotation = Quaternion::identity(),
                      Color4 color = {1, 1, 1, 1});

        void draw_sphere(Vector3 center, f32 radius, Color4 color = {1, 1, 1, 1}, u32 segments = 16);

        void draw_capsule(Vector3 center, f32 radius, f32 half_height, Quaternion rotation = Quaternion::identity(),
                          Color4 color = {1, 1, 1, 1}, u32 segments = 24);

        void draw_circle(Vector3 center, Vector3 normal, f32 radius, Color4 color = {1, 1, 1, 1}, u32 segments = 48);

        void draw_cone(Vector3 tip, Vector3 direction, f32 length, f32 radius, Color4 color = {1, 1, 1, 1});

        void draw_arrow(Vector3 from, Vector3 to, Color4 color = {1, 1, 1, 1});

        void draw_corners(Vector3 center, Vector3 half_extents, Quaternion rotation = Quaternion::identity(),
                          Color4 color = {1, 1, 1, 1});

        void draw_silhouette(Vector3 center, f32 radius, Vector3 eye, Color4 color = {1, 1, 1, 1});

        void draw_mesh(Handle<resources::Mesh> mesh, const Matrix4& place, Color4 color = {1, 1, 1, 1});

        void draw_frustum(const Matrix4& view_proj, Color4 color = {1, 1, 1, 1});

        void draw_axis(Vector3 pos, Quaternion rotation = Quaternion::identity(), f32 size = 1.0f);

        void draw_grid(const DebugGrid& grid) {
            m_grid = grid;
        }

        [[nodiscard]] const std::optional<DebugGrid>& grid() const noexcept {
            return m_grid;
        }

        struct Target {
            graphics::DeviceContext& gpu;
            u32 view_id{0};
            std::function<void()> before_each;
        };

        void draw(const Target& target);
        void clear();

      private:
        static u32 pack_rgba(Color4 c) noexcept;
        void push_line(Vector3 a, Vector3 b, u32 color);
        void fill_round(Vector3 center, f32 radius, f32 half_height, Quaternion rotation, Color4 color);

        struct Shapes {
            std::vector<DebugVertex> faces;
            std::vector<DebugVertex> lines;
        };

        struct Solid {
            Handle<resources::Mesh> mesh;
            Matrix4 place;
            Color4 color;
            DebugLayer layer;
            f32 fill;
        };

        void draw_vertices(const Target& target, const std::vector<DebugVertex>& vertices,
                           const graphics::PipelineState& state) const;
        void draw_solid(const Target& target, const Solid& solid, const Color4& color, Handle<graphics::Buffer> indices,
                        const graphics::PipelineState& state) const;

        resources::ResourceManager& m_resources;
        Handle<graphics::Shader> m_shader;
        graphics::UniformId m_solid_color;

        Shapes m_in_scene;
        Shapes m_on_top;
        std::vector<Solid> m_solids;
        std::optional<DebugGrid> m_grid;
        DebugLayer m_layer{DebugLayer::InScene};
        f32 m_fill{0.0f};
    };

} // namespace star::rendering
