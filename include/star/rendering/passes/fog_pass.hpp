#pragma once

#include "star/graphics/device_context.hpp"
#include "star/rendering/render_pass.hpp"

namespace star::graphics {
    class Device;
} // namespace star::graphics

namespace star::resources {
    class ResourceManager;
} // namespace star::resources

namespace star::rendering {
    class RenderSystem;
    class Viewport;

    class FogPass final : public IRenderPass {
      public:
        FogPass(graphics::Device& device, resources::ResourceManager& resources, RenderSystem& render_system);

        [[nodiscard]] std::string_view name() const override {
            return "Fog";
        }

        [[nodiscard]] u8 priority() const override {
            return 90;
        }

        void render(const RenderContext& ctx) override;

      private:
        void resolve_uniforms(graphics::DeviceContext& gpu);

        graphics::Device& m_device;
        resources::ResourceManager& m_resources;
        RenderSystem& m_render_system;

        graphics::UniformId m_air;
        graphics::UniformId m_color;
        graphics::UniformId m_noise;
        graphics::UniformId m_s_before;
        graphics::UniformId m_s_lit;
    };

    class FogSkyPass final : public IRenderPass {
      public:
        FogSkyPass(resources::ResourceManager& resources, RenderSystem& render_system)
            : m_resources(resources), m_render_system(render_system) {}

        [[nodiscard]] std::string_view name() const override {
            return "FogSky";
        }

        [[nodiscard]] u8 priority() const override {
            return 155;
        }

        void render(const RenderContext& ctx) override;

      private:
        resources::ResourceManager& m_resources;
        RenderSystem& m_render_system;
        graphics::UniformId m_s_fog;
    };
} // namespace star::rendering
