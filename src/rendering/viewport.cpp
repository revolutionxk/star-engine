#include "star/rendering/viewport.hpp"

#include "star/core/common.hpp"
#include "star/ecs/components/camera.hpp"
#include "star/ecs/components/transform.hpp"
#include "star/graphics/device.hpp"
#include "star/graphics/device_context.hpp"
#include "star/graphics/texture.hpp"
#include "star/rendering/render_target.hpp"

namespace star::rendering {
    constexpr u32 BACKGROUND = 0x303030ff;
    constexpr u32 JITTER_STEPS = 16;

    static f32 halton(u32 index, const u32 base) {
        f32 f = 1.0f;
        f32 r = 0.0f;
        while (index > 0) {
            f /= static_cast<f32>(base);
            r += f * static_cast<f32>(index % base);
            index /= base;
        }
        return r;
    }

    Viewport::Viewport(graphics::Device& device, const ViewportOutput output)
        : m_device(&device), m_output(output), m_resources(device), m_light_grid(device) {
        create_render_targets();
        STAR_LOG_INFO(LogCategory::Rendering, "Viewport created ({}x{})", m_width, m_height);
    }

    Viewport::~Viewport() {
        m_resources.clear();
        STAR_LOG_INFO(LogCategory::Rendering, "Viewport destroyed");
    }

    void Viewport::resize(const u32 width, const u32 height) {
        if (width == 0 || height == 0 || (m_width == width && m_height == height)) {
            return;
        }

        m_width = width;
        m_height = height;

        STAR_LOG_INFO(LogCategory::Rendering, "Viewport resized to {}x{}", width, height);

        m_steady_frames = 0;
        create_render_targets();
    }

    void Viewport::bind_target(graphics::DeviceContext& context, const u32 view_id, const RenderTarget* target,
                               const graphics::ClearFlags clear) const {
        const bool has_target = target && target->is_valid();
        context.set_view_framebuffer(view_id, has_target ? target->framebuffer() : Handle<graphics::Framebuffer>{});
        context.set_view_rect(view_id, 0, 0, static_cast<u16>(m_width), static_cast<u16>(m_height));
        context.set_view_clear(view_id, clear, BACKGROUND, 1.0f, 0);
        if (m_has_camera)
            context.set_view_transform(view_id, m_view_matrix,
                                       m_taa_enabled ? m_render_projection : m_projection_matrix);
    }

    void Viewport::bind_geometry(graphics::DeviceContext& context, const u32 view_id) const {
        bind_target(context, view_id, m_geometry_target.get(), graphics::ClearFlags::ColorDepth);
        context.touch(view_id);
    }

    void Viewport::bind(graphics::DeviceContext& context, const u32 view_id) const {
        bind_target(context, view_id, m_render_target.get(), graphics::ClearFlags::Color);
        context.touch(view_id);
    }

    void Viewport::bind_overlay(graphics::DeviceContext& context, const u32 view_id) const {
        bind_target(context, view_id, m_render_target.get(), graphics::ClearFlags::None);
    }

    void Viewport::update_temporal() {
        ++m_steady_frames;
        m_prev_view_proj = m_cur_view_proj;
        m_cur_view_proj = m_projection_matrix * m_view_matrix;

        if (!m_taa_enabled || m_width == 0 || m_height == 0) {
            m_render_projection = m_projection_matrix;
            return;
        }

        ++m_taa_index;
        const u32 step = m_taa_index % JITTER_STEPS + 1;
        const f32 jx = (halton(step, 2) - 0.5f) * 2.0f / static_cast<f32>(m_width);
        const f32 jy = (halton(step, 3) - 0.5f) * 2.0f / static_cast<f32>(m_height);
        m_render_projection = m_projection_matrix;
        m_render_projection(2, 0) += jx;
        m_render_projection(2, 1) += jy;
    }

    void Viewport::set_camera(const components::Camera& camera, const components::Transform& transform) {
        m_has_camera = true;
        update_camera_matrices(camera, transform);
    }

    Handle<graphics::Texture> Viewport::color_texture() const {
        if (m_display_target && m_display_target->is_valid()) {
            return m_display_target->color_texture(0);
        }
        if (m_render_target && m_render_target->is_valid()) {
            return m_render_target->color_texture(0);
        }
        return {};
    }

    Handle<graphics::Texture> Viewport::hdr_color_texture() const {
        if (m_render_target && m_render_target->is_valid()) {
            return m_render_target->color_texture(0);
        }
        return {};
    }

    Handle<graphics::Texture> Viewport::hdr_normal_texture() const {
        return m_geometry_target ? m_geometry_target->color_texture(0) : Handle<graphics::Texture>{};
    }

    Handle<graphics::Texture> Viewport::hdr_velocity_texture() const {
        return m_geometry_target ? m_geometry_target->color_texture(1) : Handle<graphics::Texture>{};
    }

    Handle<graphics::Texture> Viewport::hdr_depth_texture() const {
        return m_geometry_target ? m_geometry_target->depth_texture() : Handle<graphics::Texture>{};
    }

    Handle<graphics::Framebuffer> Viewport::display_framebuffer() const {
        if (m_display_target && m_display_target->is_valid()) {
            return m_display_target->framebuffer();
        }
        return {};
    }

    void Viewport::create_render_targets() {
        using graphics::TextureFormat;
        m_render_target = std::make_unique<RenderTarget>();
        m_geometry_target = std::make_unique<RenderTarget>();
        bool created =
            m_geometry_target->create(*m_device, m_width, m_height, {TextureFormat::RGB10A2, TextureFormat::RG16F},
                                      {.depth = true, .depth_format = TextureFormat::D32F});
        created = created && m_render_target->create(*m_device, m_width, m_height, {TextureFormat::RGBA16F},
                                                     {.shared_depth = m_geometry_target->depth_texture()});

        if (m_output == ViewportOutput::Texture) {
            m_display_target = std::make_unique<RenderTarget>();
            created &= m_display_target->create(*m_device, m_width, m_height, {TextureFormat::RGBA8});
        }

        if (!created) {
            STAR_LOG_ERROR(LogCategory::Rendering, "Failed to create viewport render targets");
            m_render_target.reset();
            m_geometry_target.reset();
            m_display_target.reset();
        }
    }

    bool Viewport::needs_uv_y_flip() const {
        return m_device->caps().origin_bottom_left;
    }

    void Viewport::update_camera_matrices(const components::Camera& camera, const components::Transform& transform) {
        m_camera_position = transform.position;
        m_near_plane = camera.near_plane;
        m_far_plane = camera.far_plane;

        const auto transform_matrix = transform.to_matrix();
        m_view_matrix = Matrix4::inverse(transform_matrix);

        const f32 aspect = aspect_ratio();
        m_projection_matrix = Matrix4::perspective(radians(camera.fov_y), aspect, camera.near_plane, camera.far_plane,
                                                   m_device->caps().homogeneous_depth);
    }

} // namespace star::rendering
