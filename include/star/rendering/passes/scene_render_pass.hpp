#pragma once

#include "star/rendering/render_pass.hpp"

namespace star::rendering {
    class RenderSystem;
}

namespace star::rendering {

    class SceneRenderPass final : public IRenderPass {
      public:
        explicit SceneRenderPass(RenderSystem& render_system);
        ~SceneRenderPass() override = default;

        [[nodiscard]] std::string_view name() const override {
            return "SceneRenderPass";
        }

        [[nodiscard]] u8 priority() const override {
            return 100;
        }

        void render(const RenderContext& ctx) override;

      private:
        RenderSystem& m_render_system;
    };

} // namespace star::rendering
