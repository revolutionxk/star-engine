#pragma once
#include "star/rendering/render_pass.hpp"

namespace star::rendering {
    class DebugRenderer;

    class DebugRenderPass final : public IRenderPass {
      public:
        explicit DebugRenderPass(DebugRenderer& debug_renderer);

        std::string_view name() const override {
            return "Debug";
        }

        u8 priority() const override {
            return 200;
        }

        std::vector<std::string_view> dependencies() const override {
            return {"SceneRenderPass"};
        }

        void render(const RenderContext& ctx) override;
        void post_render(const FrameContext& frame) override;

      private:
        DebugRenderer& m_debug_renderer;
    };

} // namespace star::rendering
