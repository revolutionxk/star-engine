#pragma once

#include "star/rendering/passes/post_pass.hpp"

namespace star::rendering {
    class RenderSystem;

    class HalfDepthPass final : public PostPass {
      public:
        HalfDepthPass(graphics::Device& device, resources::ResourceManager& resources,
                      const PostProcessSettings& settings, RenderSystem& render_system);

        [[nodiscard]] std::string_view name() const override {
            return "HalfDepth";
        }

        [[nodiscard]] u8 priority() const override {
            return 65;
        }

        void render(const RenderContext& ctx) override;

      private:
        void resolve_uniforms(graphics::DeviceContext& gpu) override;

        RenderSystem& m_render_system;
        graphics::UniformId m_s_depth;
    };

    class SsaoPass final : public PostPass {
      public:
        SsaoPass(graphics::Device& device, resources::ResourceManager& resources, const PostProcessSettings& settings,
                 RenderSystem& render_system);

        [[nodiscard]] std::string_view name() const override {
            return "Occlusion";
        }

        [[nodiscard]] u8 priority() const override {
            return 70;
        }

        void render(const RenderContext& ctx) override;

      private:
        void resolve_uniforms(graphics::DeviceContext& gpu) override;

        RenderSystem& m_render_system;
        graphics::UniformId m_params;
        graphics::UniformId m_size;
        graphics::UniformId m_s_depth;
        graphics::UniformId m_s_geometry;
        graphics::UniformId m_s_ao;
        graphics::UniformId m_s_full_depth;
    };
} // namespace star::rendering
