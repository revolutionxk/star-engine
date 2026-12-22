#pragma once

#include <memory>
#include <vector>

#include "star/graphics/device_context.hpp"
#include "star/rendering/render_pass.hpp"
#include "star/rendering/render_target.hpp"
#include "star/ui/screen.hpp"

namespace star::resources {
    class ResourceManager;
} // namespace star::resources

namespace star::ui {
    class Canvas;
    class UiRenderer;

    class UiPass final : public rendering::IRenderPass {
      public:
        enum class Stage : u8 {
            Viewports,
            Window
        };

        UiPass(Stage stage, UiRenderer& renderer, const std::vector<std::unique_ptr<Canvas>>& canvases)
            : m_stage(stage), m_renderer(renderer), m_canvases(canvases) {}

        [[nodiscard]] std::string_view name() const override {
            return m_stage == Stage::Window ? "UiWindowPass" : "UiViewportPass";
        }

        [[nodiscard]] u8 priority() const override {
            return m_stage == Stage::Window ? 255 : 245;
        }

        [[nodiscard]] rendering::PassScope scope() const override {
            return rendering::PassScope::Global;
        }

        void render(const rendering::RenderContext& ctx) override;

      private:
        void draw(const rendering::RenderContext& ctx, Canvas& canvas);
        void draw(const rendering::RenderContext& ctx, const Canvas& canvas, const Screen& screen,
                  const rendering::RenderTarget& target, Handle<graphics::Framebuffer> destination);

        Stage m_stage;
        UiRenderer& m_renderer;
        const std::vector<std::unique_ptr<Canvas>>& m_canvases;
        graphics::UniformId m_post_params;
        graphics::UniformId m_s_src;
    };
} // namespace star::ui
