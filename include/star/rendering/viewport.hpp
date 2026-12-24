#pragma once

#include <memory>
#include <string>

#include "star/core/handle.hpp"
#include "star/core/types.hpp"
#include "star/ecs/components/camera.hpp"
#include "star/ecs/components/transform.hpp"
#include "star/rendering/light_grid.hpp"
#include "star/rendering/view_mode.hpp"
#include "star/rendering/view_resources.hpp"

namespace star::graphics {
    class Device;
    class DeviceContext;
    enum class ClearFlags : u8;
    struct Framebuffer;
    struct Texture;
} // namespace star::graphics

namespace star::rendering {
    class RenderTarget;

    enum class ViewportOutput : u8 {
        Window,
        Texture,
    };

    class Viewport {
      public:
        explicit Viewport(graphics::Device& device, ViewportOutput output = ViewportOutput::Window,
                          std::string name = "Screen");
        ~Viewport();

        Viewport(const Viewport&) = delete;
        Viewport& operator=(const Viewport&) = delete;

        void allocate();
        void resize(u32 width, u32 height);
        void set_render_scale(f32 scale);
        void forget_history();

        void bind_geometry(graphics::DeviceContext& context, u32 view_id) const;
        void bind(graphics::DeviceContext& context, u32 view_id) const;
        void bind_overlay(graphics::DeviceContext& context, u32 view_id) const;

        void set_camera(const components::Camera& camera, const components::Transform& transform);

        [[nodiscard]] Handle<graphics::Texture> color_texture() const;
        [[nodiscard]] Handle<graphics::Texture> hdr_color_texture() const;
        [[nodiscard]] Handle<graphics::Texture> hdr_normal_texture() const;
        [[nodiscard]] Handle<graphics::Texture> hdr_velocity_texture() const;
        [[nodiscard]] Handle<graphics::Texture> hdr_depth_texture() const;
        [[nodiscard]] Handle<graphics::Framebuffer> display_framebuffer() const;

        [[nodiscard]] ViewResources& resources() noexcept {
            return m_resources;
        }

        [[nodiscard]] const ViewResources& resources() const noexcept {
            return m_resources;
        }

        [[nodiscard]] LightGrid& light_grid() noexcept {
            return m_light_grid;
        }

        [[nodiscard]] const LightGrid& light_grid() const noexcept {
            return m_light_grid;
        }

        [[nodiscard]] u32 width() const {
            return m_width;
        }

        [[nodiscard]] u32 height() const {
            return m_height;
        }

        [[nodiscard]] f32 render_scale() const noexcept {
            return m_render_scale;
        }

        [[nodiscard]] u32 render_width() const noexcept;
        [[nodiscard]] u32 render_height() const noexcept;

        [[nodiscard]] Ray ray_through(const Vector2& place) const {
            return Ray::through_screen(m_cur_view_proj, place);
        }

        [[nodiscard]] f32 aspect_ratio() const {
            return m_width > 0 && m_height > 0 ? static_cast<f32>(m_width) / static_cast<f32>(m_height) : 16.0f / 9.0f;
        }

        [[nodiscard]] const Matrix4& view_matrix() const {
            return m_view_matrix;
        }

        [[nodiscard]] const Matrix4& projection_matrix() const {
            return m_projection_matrix;
        }

        [[nodiscard]] const Matrix4& jittered_projection() const {
            return m_render_projection;
        }

        [[nodiscard]] const Vector3& camera_position() const {
            return m_camera_position;
        }

        [[nodiscard]] bool looks_for_hidden() noexcept {
            if (m_frames_of_rest == 0)
                return true;
            --m_frames_of_rest;
            return false;
        }

        void rest_from_hidden(const u32 frames) noexcept {
            m_frames_of_rest = frames;
        }

        [[nodiscard]] f32 near_plane() const noexcept {
            return m_near_plane;
        }

        [[nodiscard]] f32 far_plane() const noexcept {
            return m_far_plane;
        }

        void set_mode(const ViewMode mode) noexcept {
            m_mode = mode;
        }

        [[nodiscard]] ViewMode mode() const noexcept {
            return m_mode;
        }

        void set_taa_enabled(const bool enabled) {
            m_taa_enabled = enabled;
        }

        [[nodiscard]] bool taa_enabled() const {
            return m_taa_enabled;
        }

        [[nodiscard]] bool has_history() const noexcept {
            return m_steady_frames > 1;
        }

        [[nodiscard]] u32 taa_index() const {
            return m_taa_index;
        }

        [[nodiscard]] const Vector2& jitter() const noexcept {
            return m_jitter;
        }

        void set_background(const u32 color) noexcept {
            m_background = color;
        }

        void update_temporal();
        void publish_targets();

        [[nodiscard]] const Matrix4& prev_view_proj() const {
            return m_prev_view_proj;
        }

        [[nodiscard]] const Matrix4& cur_view_proj() const {
            return m_cur_view_proj;
        }

        [[nodiscard]] bool has_camera() const {
            return m_has_camera;
        }

        [[nodiscard]] bool needs_uv_y_flip() const;

      private:
        void bind_target(graphics::DeviceContext& context, u32 view_id, const RenderTarget* target,
                         graphics::ClearFlags clear) const;
        void create_scene_targets();
        void create_display_target();
        void update_camera_matrices(const components::Camera& camera, const components::Transform& transform);

        graphics::Device* m_device;
        ViewportOutput m_output;
        std::string m_name;
        ViewResources m_resources;
        LightGrid m_light_grid;

        u32 m_width{1280};
        u32 m_height{720};
        f32 m_render_scale{1.0f};

        std::unique_ptr<RenderTarget> m_geometry_target;
        std::unique_ptr<RenderTarget> m_render_target;
        std::unique_ptr<RenderTarget> m_display_target;

        Matrix4 m_view_matrix{Matrix4::identity()};
        Matrix4 m_projection_matrix{Matrix4::identity()};
        Vector3 m_camera_position{0.0f, 0.0f, 0.0f};
        f32 m_near_plane{0.1f};
        u32 m_frames_of_rest{0};
        f32 m_far_plane{1000.0f};
        bool m_has_camera{false};

        ViewMode m_mode{ViewMode::Lit};
        u32 m_background{0x303030ff};
        bool m_taa_enabled{false};
        u32 m_taa_index{0};
        u32 m_steady_frames{0};
        Vector2 m_jitter{0.0f, 0.0f};
        Matrix4 m_render_projection{Matrix4::identity()};
        Matrix4 m_cur_view_proj{Matrix4::identity()};
        Matrix4 m_prev_view_proj{Matrix4::identity()};
    };

} // namespace star::rendering
