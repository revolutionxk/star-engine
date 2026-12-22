#pragma once

#include "star/rendering/passes/post_pass.hpp"

namespace star::rendering {
    class RenderSystem;

    class SsrPass final : public PostPass {
      public:
        SsrPass(graphics::Device& device, resources::ResourceManager& resources, const PostProcessSettings& settings,
                RenderSystem& render_system);

        [[nodiscard]] std::string_view name() const override {
            return "Reflections";
        }

        [[nodiscard]] u8 priority() const override {
            return 80;
        }

        void render(const RenderContext& ctx) override;

      private:
        void resolve_uniforms(graphics::DeviceContext& gpu) override;

        RenderSystem& m_render_system;
        graphics::UniformId m_params;
        graphics::UniformId m_s_depth;
        graphics::UniformId m_s_geometry;
        graphics::UniformId m_s_velocity;
        graphics::UniformId m_s_history;
        graphics::UniformId m_s_traced;
        graphics::UniformId m_s_half_depth;
    };
} // namespace star::rendering
