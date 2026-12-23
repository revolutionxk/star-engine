#pragma once

#include "star/rendering/passes/post_pass.hpp"

namespace star::rendering {
    class RenderSystem;

    class TaaPass final : public PostPass {
      public:
        TaaPass(graphics::Device& device, resources::ResourceManager& resources, const PostProcessSettings& settings,
                RenderSystem& render_system);

        [[nodiscard]] std::string_view name() const override {
            return "Taa";
        }

        [[nodiscard]] u8 priority() const override {
            return 208;
        }

        void render(const RenderContext& ctx) override;

      private:
        void resolve_uniforms(graphics::DeviceContext& gpu) override;

        RenderSystem& m_render_system;
        graphics::UniformId m_params;
        graphics::UniformId m_shift;
        graphics::UniformId m_s_current;
        graphics::UniformId m_s_history;
        graphics::UniformId m_s_depth;
        graphics::UniformId m_s_velocity;
    };
} // namespace star::rendering
