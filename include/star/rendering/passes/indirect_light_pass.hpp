#pragma once

#include <memory>
#include <vector>

#include "star/core/handle.hpp"
#include "star/rendering/indirect/indirect_light.hpp"
#include "star/rendering/render_pass.hpp"

namespace star::rendering {
    class RenderSystem;

    class IndirectLightPass final : public IRenderPass {
      public:
        IndirectLightPass(graphics::Device& device, const resources::ResourceManager& resources,
                          RenderSystem& render_system, JobSystem& jobs);
        ~IndirectLightPass() override;

        [[nodiscard]] std::string_view name() const override {
            return "IndirectLight";
        }

        [[nodiscard]] u8 priority() const override {
            return 12;
        }

        void render(const RenderContext& ctx) override;

      private:
        void follow_sky(const RenderContext& ctx);

        graphics::Device& m_device;
        RenderSystem& m_render_system;
        IndirectLight m_light;

        std::shared_ptr<const SkyMap> m_sky;
        Handle<graphics::Texture> m_seen_map;
        u32 m_seen_revision{0};
        f32 m_seen_intensity{0.0f};
        Color3 m_seen_ambient{-1.0f, -1.0f, -1.0f};

        Handle<graphics::Texture> m_readback;
        u32 m_readback_width{0};
        std::vector<u16> m_pixels;
        u32 m_ready_frame{0};
        bool m_is_reading{false};
        u64 m_updated_in{0};
    };
} // namespace star::rendering
