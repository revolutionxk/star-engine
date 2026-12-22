#pragma once

#include "star/rendering/passes/post_pass.hpp"

namespace star::rendering {
    class RenderSystem;
    struct ImageEffect;

    class EffectPass final : public PostPass {
      public:
        EffectPass(graphics::Device& device, resources::ResourceManager& resources, const PostProcessSettings& settings,
                   RenderSystem& render_system, resources::ShaderKind kind);

        [[nodiscard]] std::string_view name() const override {
            return m_kind == resources::ShaderKind::Effect ? "Effects" : "Grades";
        }

        [[nodiscard]] u8 priority() const override {
            return m_kind == resources::ShaderKind::Effect ? 212 : 220;
        }

        void render(const RenderContext& ctx) override;

      private:
        void resolve_uniforms(graphics::DeviceContext& gpu) override;
        [[nodiscard]] const RenderTarget* next_target(Viewport& viewport, bool is_last, bool is_odd) const;

        RenderSystem& m_render_system;
        resources::ShaderKind m_kind;
        graphics::UniformId m_s_color;
        graphics::UniformId m_s_depth;
        graphics::UniformId m_s_normal;
    };
} // namespace star::rendering
