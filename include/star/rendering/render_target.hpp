#pragma once

#include <string>
#include <vector>

#include "star/core/handle.hpp"
#include "star/core/types.hpp"
#include "star/graphics/device.hpp"
#include "star/graphics/framebuffer.hpp"
#include "star/graphics/texture.hpp"

namespace star::rendering {
    struct RenderTargetOptions {
        std::string name{};
        bool depth{false};
        graphics::TextureFormat depth_format{graphics::TextureFormat::D24S8};
        Handle<graphics::Texture> shared_depth{};
        bool multisampled{false};
        bool has_mips{false};
        u32 layers{1};
        graphics::TextureWrap wrap{graphics::TextureWrap::Clamp};
    };

    class RenderTarget {
      public:
        RenderTarget() = default;
        ~RenderTarget();

        bool create(graphics::Device& device, u32 width, u32 height, std::vector<graphics::TextureFormat> color_formats,
                    const RenderTargetOptions& options = {});

        void destroy();

        bool resize(u32 width, u32 height);

        [[nodiscard]] Handle<graphics::Framebuffer> framebuffer() const {
            return m_framebuffer;
        }

        [[nodiscard]] Handle<graphics::Texture> color_texture(const u32 index = 0) const {
            if (index < m_color_textures.size()) {
                return m_color_textures[index];
            }
            return {};
        }

        [[nodiscard]] Handle<graphics::Texture> depth_texture() const {
            return m_depth_texture;
        }

        [[nodiscard]] u32 color_attachment_count() const {
            return static_cast<u32>(m_color_textures.size());
        }

        [[nodiscard]] u32 width() const {
            return m_width;
        }

        [[nodiscard]] u32 height() const {
            return m_height;
        }

        [[nodiscard]] bool is_valid() const {
            return m_framebuffer.is_valid();
        }

      private:
        graphics::Device* m_device{nullptr};
        Handle<graphics::Framebuffer> m_framebuffer{};
        std::vector<Handle<graphics::Texture>> m_color_textures;
        Handle<graphics::Texture> m_depth_texture{};

        std::vector<graphics::TextureFormat> m_color_formats;
        RenderTargetOptions m_options{};
        u32 m_width{0};
        u32 m_height{0};
    };
} // namespace star::rendering
