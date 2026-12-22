#pragma once

#include "star/graphics/device_context.hpp"
#include "star/rendering/render_pass.hpp"
#include "star/rendering/render_target.hpp"

namespace star::graphics {
    class Device;
} // namespace star::graphics

namespace star::resources {
    class ResourceManager;
} // namespace star::resources

namespace star::rendering {
    class EnvironmentAtlas {
      public:
        static constexpr u32 LEVELS = 6;
        static constexpr u32 SKY_STRIPS = LEVELS + 1;

        struct Source {
            Handle<graphics::Texture> map{};
            u32 width{1};
            u32 height{1};
            f32 max_mip{0.0f};
        };

        EnvironmentAtlas(graphics::Device& device, resources::ResourceManager& resources)
            : m_device(device), m_resources(resources) {}

        void fit(u32 width, u32 probes);
        void release();

        void bake_sky(const RenderContext& ctx, const Source& source);
        void bake_probe(const RenderContext& ctx, const Source& source, u32 probe);

        [[nodiscard]] static u32 first_strip_of(const u32 probe) noexcept {
            return SKY_STRIPS + probe * LEVELS;
        }

        [[nodiscard]] u32 strips() const noexcept {
            return SKY_STRIPS + m_probes * LEVELS;
        }

        [[nodiscard]] u32 width() const noexcept {
            return m_target.width();
        }

        [[nodiscard]] Handle<graphics::Texture> texture() const {
            return m_target.is_valid() ? m_target.color_texture() : Handle<graphics::Texture>{};
        }

        [[nodiscard]] u32 revision() const noexcept {
            return m_revision;
        }

      private:
        void draw_levels(const RenderContext& ctx, const Source& source, u32 first_strip);
        void draw_strip(const RenderContext& ctx, const Source& source, u32 strip, const Vector4& bake, bool is_soft);

        graphics::Device& m_device;
        resources::ResourceManager& m_resources;
        RenderTarget m_target;
        u32 m_probes{0};
        u32 m_revision{0};

        graphics::UniformId m_post_params;
        graphics::UniformId m_bake_params;
        graphics::UniformId m_s_src;
    };
} // namespace star::rendering
