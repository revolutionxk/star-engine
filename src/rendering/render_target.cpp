#include "star/rendering/render_target.hpp"

#include "star/core/common.hpp"

namespace star::rendering {
    RenderTarget::~RenderTarget() {
        destroy();
    }

    bool RenderTarget::create(graphics::Device& device, const u32 width, const u32 height,
                              std::vector<graphics::TextureFormat> color_formats, const bool has_depth,
                              const graphics::TextureWrap wrap) {
        STAR_ASSERT(width > 0 && height > 0 && !color_formats.empty(), "Render target of {}x{} with {} colors", width,
                    height, color_formats.size());
        destroy();

        m_device = &device;
        m_width = width;
        m_height = height;
        m_has_depth = has_depth;
        m_wrap = wrap;
        m_color_formats = std::move(color_formats);

        const auto create_attachment = [&](const graphics::TextureFormat format) {
            return m_device->create_texture({
                .width = width,
                .height = height,
                .format = format,
                .usage = graphics::TextureUsage::RenderTarget,
                .wrap = m_wrap,
            });
        };

        for (const auto format : m_color_formats) {
            m_color_textures.push_back(create_attachment(format));
            if (!m_color_textures.back().is_valid()) {
                STAR_LOG_ERROR(LogCategory::Graphics, "RenderTarget: Failed to create a color texture");
                destroy();
                return false;
            }
        }

        if (has_depth) {
            m_depth_texture = create_attachment(graphics::TextureFormat::D24S8);
            if (!m_depth_texture.is_valid()) {
                STAR_LOG_ERROR(LogCategory::Graphics, "RenderTarget: Failed to create depth texture");
                destroy();
                return false;
            }
        }

        m_framebuffer = m_device->create_framebuffer(
            {.width = width, .height = height, .colors = m_color_textures, .depth = m_depth_texture});
        if (!m_framebuffer.is_valid()) {
            destroy();
            return false;
        }

        return true;
    }

    void RenderTarget::destroy() {
        if (!m_device) {
            return;
        }

        if (m_framebuffer.is_valid()) {
            m_device->destroy_framebuffer(m_framebuffer);
            m_framebuffer = {};
        }

        for (auto& texture : m_color_textures) {
            if (texture.is_valid()) {
                m_device->destroy_texture(texture);
            }
        }
        m_color_textures.clear();

        if (m_depth_texture.is_valid()) {
            m_device->destroy_texture(m_depth_texture);
            m_depth_texture = {};
        }

        m_device = nullptr;
        m_width = 0;
        m_height = 0;
        m_has_depth = false;
        m_color_formats.clear();
    }

    bool RenderTarget::resize(const u32 width, const u32 height) {
        if (!m_device) {
            STAR_LOG_ERROR(LogCategory::Graphics, "RenderTarget: Cannot resize without device");
            return false;
        }

        if (width == m_width && height == m_height) {
            return true;
        }

        return create(*m_device, width, height, m_color_formats, m_has_depth, m_wrap);
    }
} // namespace star::rendering
