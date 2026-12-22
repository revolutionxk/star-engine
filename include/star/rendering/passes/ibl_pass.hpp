#pragma once

#include "star/core/handle.hpp"
#include "star/core/types.hpp"
#include "star/graphics/device_context.hpp"
#include "star/math/math.hpp"
#include "star/rendering/render_pass.hpp"
#include "star/rendering/render_system.hpp"
#include "star/rendering/render_target.hpp"
#include "star/resources/shader/builtin_shaders.hpp"

namespace star::graphics {
    class Device;
    struct Shader;
} // namespace star::graphics

namespace star::resources {
    class ResourceManager;
} // namespace star::resources

namespace star::rendering {
    class IblPass final : public IRenderPass {
      public:
        IblPass(graphics::Device& device, resources::ResourceManager& resources, RenderSystem& render_system);
        ~IblPass() override;

        [[nodiscard]] std::string_view name() const override {
            return "IblPass";
        }

        [[nodiscard]] u8 priority() const override {
            return 10;
        }

        void render(const RenderContext& ctx) override;

      private:
        static constexpr u32 BRDF_SIZE = 256;
        static constexpr u32 IRRADIANCE_WIDTH = 128;
        static constexpr u32 SPECULAR_WIDTH = 512;
        static constexpr u32 SPECULAR_LEVELS = 6;

        void resolve_uniforms(graphics::DeviceContext& gpu);

        void bake_brdf(const RenderContext& ctx);
        bool bake_environment(const RenderContext& ctx, const RenderSystem::EnvironmentState& source);
        void release_environment();

        graphics::Device& m_device;
        resources::ResourceManager& m_resources;
        RenderSystem& m_render_system;

        RenderTarget m_brdf;
        RenderTarget m_irradiance;
        RenderTarget m_specular;

        graphics::UniformId m_post_params;
        graphics::UniformId m_bake_params;
        graphics::UniformId m_s_src;

        Handle<graphics::Texture> m_baked_source;
        u32 m_baked_revision{0};
        bool m_brdf_ready = false;
    };
} // namespace star::rendering
