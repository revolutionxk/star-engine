#pragma once

#include "star/core/handle.hpp"
#include "star/core/types.hpp"
#include "star/graphics/device_context.hpp"
#include "star/rendering/environment_atlas.hpp"
#include "star/rendering/render_pass.hpp"
#include "star/rendering/render_system.hpp"
#include "star/rendering/render_target.hpp"

namespace star::graphics {
    class Device;
} // namespace star::graphics

namespace star::resources {
    class ResourceManager;
} // namespace star::resources

namespace star::rendering {
    class IblPass final : public IRenderPass {
      public:
        IblPass(graphics::Device& device, resources::ResourceManager& resources, RenderSystem& render_system);

        [[nodiscard]] std::string_view name() const override {
            return "IblPass";
        }

        [[nodiscard]] u8 priority() const override {
            return 10;
        }

        void render(const RenderContext& ctx) override;

        [[nodiscard]] EnvironmentAtlas& atlas() noexcept {
            return m_atlas;
        }

      private:
        void bake_dfg(const RenderContext& ctx);
        void fit_atlas(const RenderContext& ctx);

        graphics::Device& m_device;
        resources::ResourceManager& m_resources;
        RenderSystem& m_render_system;

        RenderTarget m_dfg;
        EnvironmentAtlas m_atlas;
        graphics::UniformId m_post_params;

        Handle<graphics::Texture> m_baked_source;
        u32 m_baked_revision{0};
        u32 m_seen_atlas{0};
    };
} // namespace star::rendering
