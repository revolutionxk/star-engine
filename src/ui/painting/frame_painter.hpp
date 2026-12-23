#pragma once

#include <map>
#include <span>
#include <vector>

#include "frame.hpp"
#include "star/graphics/device_context.hpp"
#include "star/rendering/render_pass.hpp"
#include "star/rendering/render_target.hpp"
#include "target_pool.hpp"

namespace star::resources {
    class ResourceManager;
} // namespace star::resources

namespace star::ui {
    struct Surface {
        Handle<graphics::Framebuffer> framebuffer;
        Handle<graphics::Texture> image;
        u32 width{0};
        u32 height{0};
    };

    struct WindowUse {
        Handle<graphics::Framebuffer> window;
        Region area;
        bool is_read{false};
    };

    class FramePainter {
      public:
        FramePainter(graphics::Device& device, resources::ResourceManager& resources);
        ~FramePainter();

        FramePainter(const FramePainter&) = delete;
        FramePainter& operator=(const FramePainter&) = delete;

        void prepare(std::span<const WindowUse> windows);

        void paint(const rendering::RenderContext& ctx, const Frame& frame, const Surface& surface);
        void paint_window(const rendering::RenderContext& ctx, const Frame& frame,
                          Handle<graphics::Framebuffer> window);

      private:
        struct Source {
            Handle<graphics::Texture> texture;
            Vector4 place;
            Vector4 limits;
        };

        struct WindowImage {
            rendering::RenderTarget target;
            u32 idle_frames{0};
        };

        struct Uniforms {
            graphics::UniformId source, mask, behind;
            graphics::UniformId place, limits, mask_place, mask_limits, look, ways;
            graphics::UniformId behind_place, behind_limits, behind_ways;
            graphics::UniformId blur_way, blur_taps;
            graphics::UniformId gradient, gradient_shape, gradient_colors, gradient_stops;
            graphics::UniformId shadow, shadow_box, shadow_corners, shadow_edge, shadow_edge_corners;
        };

        void find_uniforms(graphics::DeviceContext& gpu);

        void run(const PaintStep& step);
        void run(const BlurStep& step);
        void submit(const Batch& batch, u32 view, const Region& strip);
        [[nodiscard]] Handle<graphics::Shader> use(const Ink& ink);

        [[nodiscard]] u32 open_view(const char* name, Handle<graphics::Framebuffer> framebuffer, u32 width, u32 height,
                                    const Region& region, u32 level, graphics::ClearFlags clear);
        [[nodiscard]] u32 open_picture(int picture);
        void copy(u32 view, const Region& region, const Source& source, graphics::BlendMode blend);
        void draw_quad(u32 view, const Region& region, const Vector4& place, Handle<graphics::Shader> shader,
                       graphics::BlendMode blend);

        [[nodiscard]] rendering::RenderTarget& sheet_for(const Region& bounds);
        [[nodiscard]] rendering::RenderTarget* target_of(int picture);
        [[nodiscard]] Source source_of(int picture) const;
        [[nodiscard]] Source source_of(Handle<graphics::Texture> texture, u32 width, u32 height, const Region& region,
                                       u32 level) const;

        graphics::Device& m_device;
        resources::ResourceManager& m_resources;
        TargetPool m_pool;
        rendering::RenderTarget m_wide_sheet;
        rendering::RenderTarget m_small_sheet;
        u32 m_widest{0};
        std::map<u32, WindowImage> m_window_images;
        Handle<graphics::Texture> m_white;
        Uniforms m_uniforms;

        const rendering::RenderContext* m_ctx{nullptr};
        const Frame* m_frame{nullptr};
        Surface m_surface;
        u32 m_geometry{0};
        std::vector<rendering::RenderTarget*> m_targets;
    };
} // namespace star::ui
