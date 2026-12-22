#pragma once

#include "star/graphics/device_context.hpp"
#include "star/rendering/render_pass.hpp"
#include "star/rendering/sky/sky_uniforms.hpp"

namespace star::resources {
    class ResourceManager;
} // namespace star::resources

namespace star::rendering {
    class RenderSystem;
    class Viewport;

    class SkyRenderPass final : public IRenderPass {
      public:
        SkyRenderPass(RenderSystem& render_system, resources::ResourceManager& resources);

        [[nodiscard]] std::string_view name() const override {
            return "SkyRenderPass";
        }

        [[nodiscard]] u8 priority() const override {
            return 150;
        }

        [[nodiscard]] std::vector<std::string_view> dependencies() const override {
            return {"SceneRenderPass"};
        }

        void render(const RenderContext& ctx) override;

      private:
        void resolve_uniforms(graphics::DeviceContext& gpu);
        void draw_atmosphere(const RenderContext& ctx, Viewport& viewport) const;
        void draw_environment(const RenderContext& ctx, const Viewport& viewport) const;

        RenderSystem& m_render_system;
        resources::ResourceManager& m_resources;

        SkyUniforms m_uniforms;
        graphics::UniformId m_skybox_params;
        graphics::UniformId m_s_env_map;
        graphics::UniformId m_s_transmittance;
        graphics::UniformId m_s_sky_view;
    };
} // namespace star::rendering
