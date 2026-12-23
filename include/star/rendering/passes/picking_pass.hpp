#pragma once

#include <optional>
#include <vector>

#include "star/core/handle.hpp"
#include "star/core/types.hpp"
#include "star/graphics/device_context.hpp"
#include "star/rendering/render_pass.hpp"
#include "star/rendering/render_target.hpp"

namespace star::graphics {
    class Device;
    struct Texture;
} // namespace star::graphics

namespace star::rendering {
    class RenderSystem;

    class PickingPass final : public IRenderPass {
      public:
        PickingPass(graphics::Device& device, RenderSystem& render_system);
        ~PickingPass() override;

        [[nodiscard]] std::string_view name() const override {
            return "PickingPass";
        }

        [[nodiscard]] u8 priority() const override {
            return 240;
        }

        [[nodiscard]] PassScope scope() const override {
            return PassScope::Global;
        }

        [[nodiscard]] bool is_enabled() const override {
            return m_request_pending && !m_awaiting_readback;
        }

        void render(const RenderContext& ctx) override;

        struct Area {
            u32 x{0};
            u32 y{0};
            u32 width{1};
            u32 height{1};
        };

        void request(const Area& area);
        [[nodiscard]] std::optional<std::vector<u64>> poll();

      private:
        graphics::Device& m_device;
        RenderSystem& m_render_system;
        RenderTarget m_target;
        Handle<graphics::Texture> m_readback;

        bool m_request_pending = false;
        Area m_area;
        Area m_readback_area;

        bool m_awaiting_readback = false;
        u32 m_ready_frame = 0;
        std::vector<u8> m_pixels;
        std::vector<u64> m_ids;
    };
} // namespace star::rendering
