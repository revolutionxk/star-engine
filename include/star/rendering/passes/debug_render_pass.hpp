#pragma once
#include "star/graphics/device_context.hpp"
#include "star/rendering/render_pass.hpp"

namespace star::rendering {
    class DebugRenderer;
    class Viewport;
    struct DebugGrid;
    struct PostProcessSettings;

    class DebugRenderPass final : public IRenderPass {
      public:
        DebugRenderPass(DebugRenderer& debug_renderer, DebugRenderer& overlays, const PostProcessSettings& settings);

        std::string_view name() const override {
            return "Debug";
        }

        u8 priority() const override {
            return 200;
        }

        std::vector<std::string_view> dependencies() const override {
            return {"Opaque"};
        }

        void render(const RenderContext& ctx) override;
        void post_render(const FrameContext& frame) override;

      private:
        void resolve_uniforms(graphics::DeviceContext& gpu);
        void set_exposure(const RenderContext& ctx, Viewport& viewport) const;
        void draw_grid(const RenderContext& ctx, Viewport& viewport, const DebugGrid& grid) const;

        DebugRenderer& m_debug_renderer;
        DebugRenderer& m_overlays;
        const PostProcessSettings& m_settings;
        graphics::UniformId m_params;
        graphics::UniformId m_exposure;
        graphics::UniformId m_post_params;
        graphics::UniformId m_view_projection;
        graphics::UniformId m_inverse_view_projection;
        graphics::UniformId m_eye;
        graphics::UniformId m_style;
        graphics::UniformId m_color;
    };

} // namespace star::rendering
