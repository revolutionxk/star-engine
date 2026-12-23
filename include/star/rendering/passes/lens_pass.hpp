#pragma once

#include "star/rendering/passes/post_pass.hpp"

namespace star::rendering {
    struct CameraSnapshot;
    class RenderSystem;

    class FocusPass final : public PostPass {
      public:
        FocusPass(graphics::Device& device, resources::ResourceManager& resources, const PostProcessSettings& settings,
                  RenderSystem& render_system);

        [[nodiscard]] std::string_view name() const override {
            return "Focus";
        }

        [[nodiscard]] u8 priority() const override {
            return 209;
        }

        void render(const RenderContext& ctx) override;

      private:
        void resolve_uniforms(graphics::DeviceContext& gpu) override;

        RenderSystem& m_render_system;
        graphics::UniformId m_focus;
        graphics::UniformId m_size;
        graphics::UniformId m_s_color;
        graphics::UniformId m_s_depth;
        graphics::UniformId m_s_blurred;
        graphics::UniformId m_s_spread;
    };

    class MotionBlurPass final : public PostPass {
      public:
        MotionBlurPass(graphics::Device& device, resources::ResourceManager& resources,
                       const PostProcessSettings& settings, RenderSystem& render_system);

        [[nodiscard]] std::string_view name() const override {
            return "MotionBlur";
        }

        [[nodiscard]] u8 priority() const override {
            return 210;
        }

        void render(const RenderContext& ctx) override;

      private:
        void resolve_uniforms(graphics::DeviceContext& gpu) override;

        RenderSystem& m_render_system;
        graphics::UniformId m_motion;
        graphics::UniformId m_tiles;
        graphics::UniformId m_s_color;
        graphics::UniformId m_s_velocity;
        graphics::UniformId m_s_depth;
        graphics::UniformId m_s_tiles;
    };
} // namespace star::rendering
