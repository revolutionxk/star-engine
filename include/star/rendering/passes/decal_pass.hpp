#pragma once

#include <array>
#include <vector>

#include "star/core/handle.hpp"
#include "star/graphics/device_context.hpp"
#include "star/math/math.hpp"
#include "star/rendering/data_texture.hpp"
#include "star/rendering/render_pass.hpp"
#include "star/rendering/render_quality.hpp"

namespace star::graphics {
    class Device;
    struct Shader;
} // namespace star::graphics

namespace star::resources {
    struct Material;
    class ResourceManager;
} // namespace star::resources

namespace star::rendering {
    struct DecalSnapshot;
    class RenderSystem;
    class Viewport;

    [[nodiscard]] constexpr u32 decal_layers(const Detail detail) noexcept {
        if (detail == Detail::Off)
            return 0;
        return detail == Detail::Low ? 2 : 3;
    }

    class DecalPass final : public IRenderPass {
      public:
        DecalPass(graphics::Device& device, resources::ResourceManager& resources, RenderSystem& render_system);

        [[nodiscard]] std::string_view name() const override {
            return "Decals";
        }

        [[nodiscard]] u8 priority() const override {
            return 62;
        }

        void pre_render(const FrameContext& frame) override;
        void render(const RenderContext& ctx) override;

      private:
        struct Item {
            const resources::Material* material{nullptr};
            std::array<Vector4, 3> rows;
            Vector3 center;
            f32 radius{0.0f};
            f32 seen_from{0.0f};
            u32 index{0};
        };

        struct Seen {
            const Item* item{nullptr};
            f32 opacity{1.0f};
        };

        void write(const DecalSnapshot& decal, const resources::Material& material);
        [[nodiscard]] std::vector<Seen> seen_by(const Viewport& viewport, Detail detail) const;
        void resolve_uniforms(graphics::DeviceContext& gpu);
        void bind(graphics::DeviceContext& gpu, const Viewport& viewport, const resources::Material& material) const;

        graphics::Device& m_device;
        resources::ResourceManager& m_resources;
        RenderSystem& m_render_system;

        std::vector<Item> m_items;
        std::vector<Vector4> m_data;
        std::vector<Vector4> m_instances;
        DataTexture m_table;

        graphics::UniformId m_s_albedo;
        graphics::UniformId m_s_normal;
        graphics::UniformId m_s_metal_rough;
        graphics::UniformId m_s_depth;
        graphics::UniformId m_s_geometry;
        graphics::UniformId m_s_table;
    };
} // namespace star::rendering
