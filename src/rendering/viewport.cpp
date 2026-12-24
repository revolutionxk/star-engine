#include "star/rendering/viewport.hpp"

#include <algorithm>
#include <cmath>

#include "star/core/common.hpp"
#include "star/ecs/components/camera.hpp"
#include "star/ecs/components/transform.hpp"
#include "star/graphics/device.hpp"
#include "star/graphics/device_context.hpp"
#include "star/graphics/texture.hpp"
#include "star/rendering/render_target.hpp"

namespace star::rendering {
    constexpr u32 INSPECTED_BACKGROUND = 0x0a0b0eff;
    constexpr f32 JITTERS_PER_PIXEL = 16.0f;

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

    Viewport::Viewport(graphics::Device& device, const ViewportOutput output, std::string name)
        : m_device(&device), m_output(output), m_name(std::move(name)), m_resources(device, m_name),
          m_light_grid(device) {}

    Viewport::~Viewport() {
        m_resources.clear();
    }

    void Viewport::allocate() {
        if (!m_render_target)
            create_scene_targets();
        if (!m_display_target)
            create_display_target();
    }

    void Viewport::resize(const u32 width, const u32 height) {
        if (width == 0 || height == 0 || (m_width == width && m_height == height)) {
            return;
        }

        m_width = width;
        m_height = height;

        STAR_LOG_INFO(LogCategory::Rendering, "Viewport resized to {}x{}", width, height);

        m_steady_frames = 0;
        if (m_render_target)
            create_scene_targets();
        if (m_display_target)
            create_display_target();
    }

    void Viewport::set_render_scale(const f32 scale) {
        if (scale == m_render_scale)
            return;
        m_render_scale = scale;
        m_steady_frames = 0;
        if (m_render_target)
            create_scene_targets();
    }

    void Viewport::forget_history() {
        m_steady_frames = 0;
        m_resources.clear();
    }

    static u32 scaled(const u32 size, const f32 scale) {
        return std::max(static_cast<u32>(std::lround(static_cast<f32>(size) * scale)), 1u);
    }

    u32 Viewport::render_width() const noexcept {
        return scaled(m_width, m_render_scale);
    }

    u32 Viewport::render_height() const noexcept {
        return scaled(m_height, m_render_scale);
    }

    void Viewport::bind_target(graphics::DeviceContext& context, const u32 view_id, const RenderTarget* target,
                               const graphics::ClearFlags clear) const {
        const bool has_target = target && target->is_valid();
        context.set_view_framebuffer(view_id, has_target ? target->framebuffer() : Handle<graphics::Framebuffer>{});
        context.set_view_rect(view_id, 0, 0, static_cast<u16>(render_width()), static_cast<u16>(render_height()));
        context.set_view_clear(view_id, clear, shows_light(m_mode) ? m_background : INSPECTED_BACKGROUND, 1.0f, 0);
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
            m_jitter = {0.0f, 0.0f};
            m_render_projection = m_projection_matrix;
            return;
        }

        ++m_taa_index;
        const auto steps = static_cast<u32>(JITTERS_PER_PIXEL / (m_render_scale * m_render_scale));
        const u32 step = m_taa_index % steps + 1;
        m_jitter = {(halton(step, 2) - 0.5f) * 2.0f / static_cast<f32>(render_width()),
                    (halton(step, 3) - 0.5f) * 2.0f / static_cast<f32>(render_height())};
        m_render_projection = m_projection_matrix;
        m_render_projection(2, 0) += m_jitter.x;
        m_render_projection(2, 1) += m_jitter.y;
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

    void Viewport::publish_targets() {
        m_resources.begin_frame();
        m_resources.publish(resource_names::HDR, hdr_color_texture());
        m_resources.publish(resource_names::LIT, hdr_color_texture());
        m_resources.publish(resource_names::NORMAL, hdr_normal_texture());
        m_resources.publish(resource_names::VELOCITY, hdr_velocity_texture());
        m_resources.publish(resource_names::DEPTH, hdr_depth_texture());
    }

    void Viewport::create_scene_targets() {
        using graphics::TextureFormat;
        m_render_target = std::make_unique<RenderTarget>();
        m_geometry_target = std::make_unique<RenderTarget>();
        const u32 width = render_width();
        const u32 height = render_height();
        if (m_geometry_target->create(
                *m_device, width, height, {TextureFormat::RGB10A2, TextureFormat::RG16F},
                {.name = m_name + ": surfaces", .depth = true, .depth_format = TextureFormat::D32F}) &&
            m_render_target->create(*m_device, width, height, {TextureFormat::RGBA16F},
                                    {.name = m_name + ": light", .shared_depth = m_geometry_target->depth_texture()}))
            return;
        STAR_LOG_ERROR(LogCategory::Rendering, "Failed to create the {}x{} targets of the scene", width, height);
        m_render_target.reset();
        m_geometry_target.reset();
    }

    void Viewport::create_display_target() {
        if (m_output != ViewportOutput::Texture)
            return;
        m_display_target = std::make_unique<RenderTarget>();
        if (m_display_target->create(*m_device, m_width, m_height, {graphics::TextureFormat::RGBA8},
                                     {.name = m_name + ": image"}))
            return;
        STAR_LOG_ERROR(LogCategory::Rendering, "Failed to create the {}x{} target of the display", m_width, m_height);
        m_display_target.reset();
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
