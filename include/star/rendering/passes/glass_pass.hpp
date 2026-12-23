#pragma once

#include "star/rendering/passes/post_pass.hpp"

namespace star::rendering {
    class RenderSystem;

    class GlassPass final : public PostPass {
      public:
        GlassPass(graphics::Device& device, resources::ResourceManager& resources, const PostProcessSettings& settings,
                  const RenderSystem& render_system);

        [[nodiscard]] std::string_view name() const override {
            return "Behind glass";
        }

        [[nodiscard]] u8 priority() const override {
            return LAST_SCENE_PRIORITY - 1;
        }

        void render(const RenderContext& ctx) override;

      private:
        void resolve_uniforms(graphics::DeviceContext& gpu) override;

        const RenderSystem& m_render_system;
        graphics::UniformId m_source;
    };
} // namespace star::rendering
