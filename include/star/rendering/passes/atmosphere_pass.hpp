#pragma once

#include <optional>

#include "star/graphics/device_context.hpp"
#include "star/rendering/render_pass.hpp"
#include "star/rendering/render_scene.hpp"
#include "star/rendering/render_target.hpp"
#include "star/rendering/sky/sky_uniforms.hpp"
#include "star/resources/shader/builtin_shaders.hpp"

namespace star::graphics {
    class Device;
} // namespace star::graphics

namespace star::resources {
    class ResourceManager;
} // namespace star::resources

namespace star::rendering {
    class RenderSystem;

    class AtmospherePass final : public IRenderPass {
      public:
        AtmospherePass(graphics::Device& device, resources::ResourceManager& resources, RenderSystem& render_system);

        [[nodiscard]] std::string_view name() const override {
            return "AtmospherePass";
        }

        [[nodiscard]] u8 priority() const override {
            return 5;
        }

        void render(const RenderContext& ctx) override;

      private:
        bool create_targets();
        void resolve_uniforms(graphics::DeviceContext& gpu);
        void draw(const RenderContext& ctx, std::string_view label, const RenderTarget& target,
                  resources::BuiltinShader shader, const AtmosphereSnapshot& sky, f32 height) const;

        graphics::Device& m_device;
        resources::ResourceManager& m_resources;
        RenderSystem& m_render_system;

        RenderTarget m_transmittance;
        RenderTarget m_multi_scatter;
        RenderTarget m_capture;

        SkyUniforms m_uniforms;
        graphics::UniformId m_post_params;
        graphics::UniformId m_s_transmittance;
        graphics::UniformId m_s_multi_scatter;
        graphics::UniformId m_cloud_shape;

        [[nodiscard]] bool clouds_moved(bool has_clouds) const;

        std::optional<AtmosphereSnapshot> m_captured;
        std::optional<components::Clouds> m_captured_clouds;
        Vector2 m_captured_drift{0.0f, 0.0f};
        u32 m_revision{0};
    };
} // namespace star::rendering
