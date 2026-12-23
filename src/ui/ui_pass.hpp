#pragma once

#include <memory>
#include <vector>

#include "star/rendering/render_pass.hpp"

namespace star::ui {
    class Canvas;
    class FramePainter;

    class UiPass final : public rendering::IRenderPass {
      public:
        enum class Stage : u8 {
            Viewports,
            Window
        };

        UiPass(Stage stage, FramePainter& painter, const std::vector<std::unique_ptr<Canvas>>& canvases)
            : m_stage(stage), m_painter(painter), m_canvases(canvases) {}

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
        Stage m_stage;
        FramePainter& m_painter;
        const std::vector<std::unique_ptr<Canvas>>& m_canvases;
    };
} // namespace star::ui
