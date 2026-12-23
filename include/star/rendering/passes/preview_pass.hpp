#pragma once

#include <vector>

#include "star/core/handle.hpp"
#include "star/graphics/device_context.hpp"
#include "star/rendering/render_pass.hpp"
#include "star/rendering/render_target.hpp"

namespace star::resources {
    struct Mesh;
} // namespace star::resources

namespace star::rendering {
    enum class PreviewChannel : u8 {
        Color,
        Red,
        Green,
        Blue,
        Alpha
    };

    struct Preview {
        u32 x{0};
        u32 y{0};
        u32 size{0};
        u32 texture{0};
        PreviewChannel channel{PreviewChannel::Color};
        Handle<resources::Mesh> mesh{};
    };

    class PreviewPass final : public IRenderPass {
      public:
        static constexpr u32 SHEET_SIZE = 1024;

        explicit PreviewPass(graphics::Device& device) : m_device(device) {}

        [[nodiscard]] std::string_view name() const override {
            return "Previews";
        }

        [[nodiscard]] u8 priority() const override {
            return 245;
        }

        [[nodiscard]] PassScope scope() const override {
            return PassScope::Global;
        }

        [[nodiscard]] bool is_enabled() const override {
            return !m_wanted.empty();
        }

        void show(std::vector<Preview> previews);
        [[nodiscard]] Handle<graphics::Texture> sheet();

        void render(const RenderContext& ctx) override;
        void post_render(const FrameContext& frame) override;

      private:
        void draw_texture(const RenderContext& ctx, const Preview& preview) const;
        void draw_mesh(const RenderContext& ctx, const Preview& preview) const;

        graphics::Device& m_device;
        RenderTarget m_sheet;
        std::vector<Preview> m_wanted;
        graphics::UniformId m_source;
        graphics::UniformId m_look;
        graphics::UniformId m_unscale;
    };
} // namespace star::rendering
