#pragma once

#include "star/graphics/device_context.hpp"
#include "star/rendering/render_pass.hpp"

namespace star::resources {
    class ResourceManager;
} // namespace star::resources

namespace star::rendering {
    class RenderSystem;

    class CloudPass final : public IRenderPass {
      public:
        CloudPass(resources::ResourceManager& resources, RenderSystem& render_system);

        [[nodiscard]] std::string_view name() const override {
            return "Clouds";
        }

        [[nodiscard]] u8 priority() const override {
            return 152;
        }

        void render(const RenderContext& ctx) override;

      private:
        resources::ResourceManager& m_resources;
        RenderSystem& m_render_system;
        graphics::UniformId m_view;
        graphics::UniformId m_s_depth;
        graphics::UniformId m_s_now;
        graphics::UniformId m_s_before;
    };
} // namespace star::rendering
