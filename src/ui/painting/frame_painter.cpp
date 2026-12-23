#include "frame_painter.hpp"

#include <algorithm>
#include <array>
#include <utility>

#include "blur.hpp"
#include "star/graphics/device.hpp"
#include "star/rendering/view_allocator.hpp"
#include "star/resources/resource_manager.hpp"
#include "star/resources/shader/builtin_shaders.hpp"

namespace star::ui {
    using graphics::BlendMode;
    using graphics::ClearFlags;
    using graphics::TextureFormat;
    using rendering::RenderTarget;
    using resources::BuiltinShader;

    constexpr u32 SHEET_HEIGHT = 256;
    constexpr u32 SHEET_STEP = 64;
    constexpr u32 SMALL_SHEET = 512;
    constexpr u32 WINDOW_FRAMES_KEPT = 120;
    constexpr u32 TRANSPARENT_BLACK = 0;

    static graphics::PipelineState flat(const BlendMode blend) {
        return {
            .blend_mode = blend,
            .cull = graphics::CullMode::None,
            .depth_test = graphics::DepthTest::None,
            .depth_write = false,
        };
    }

    FramePainter::FramePainter(graphics::Device& device, resources::ResourceManager& resources)
        : m_device(device), m_resources(resources), m_pool(device) {
        constexpr u32 white = 0xffffffff;
        m_white = m_device.create_texture(
            {.width = 1, .height = 1, .initial_data = &white, .size_in_bytes = 4, .name = "White"});
    }

    FramePainter::~FramePainter() {
        m_device.destroy_texture(m_white);
    }

    void FramePainter::prepare(const std::span<const WindowUse> windows) {
        m_pool.next_frame();
        std::erase_if(m_window_images, [](auto& entry) { return ++entry.second.idle_frames > WINDOW_FRAMES_KEPT; });

        auto& gpu = *m_device.context();
        m_widest = 0;
        for (const auto& [window, area, is_read] : windows) {
            m_widest = std::max(m_widest, static_cast<u32>(area.width()));
            gpu.divert(window, {});
        }
        for (const auto& [window, area, is_read] : windows) {
            if (!is_read || area.is_empty())
                continue;
            const auto width = static_cast<u32>(area.width());
            const auto height = static_cast<u32>(area.height());
            auto& [target, idle_frames] = m_window_images[window.id];
            idle_frames = 0;
            if (!target.is_valid() || target.width() != width || target.height() != height)
                target.create(m_device, width, height, {TextureFormat::RGBA8}, {.name = "Window"});
            gpu.divert(window, target.framebuffer());
        }
    }

    void FramePainter::paint_window(const rendering::RenderContext& ctx, const Frame& frame,
                                    const Handle<graphics::Framebuffer> window) {
        const auto width = static_cast<u32>(frame.area.width());
        const auto height = static_cast<u32>(frame.area.height());
        const auto image = m_window_images.find(window.id);
        if (!frame.reads_screen || image == m_window_images.end()) {
            paint(ctx, frame, {window, {}, width, height});
            return;
        }
        const auto& target = image->second.target;
        paint(ctx, frame, {target.framebuffer(), target.color_texture(), width, height});
        ctx.gpu.divert(window, {});
        m_ctx = &ctx;
        const u32 view = open_view("UiWindow", window, width, height, frame.area, 0, ClearFlags::None);
        copy(view, frame.area, source_of(target.color_texture(), width, height, frame.area, 0), BlendMode::Opaque);
    }

    void FramePainter::paint(const rendering::RenderContext& ctx, const Frame& frame, const Surface& surface) {
        if (frame.steps.empty())
            return;
        find_uniforms(ctx.gpu);
        const auto geometry = ctx.gpu.upload_geometry(frame.vertices.data(), static_cast<u32>(frame.vertices.size()),
                                                      graphics::VertexLayoutType::Ui, frame.indices);
        if (!geometry)
            return;
        m_ctx = &ctx;
        m_frame = &frame;
        m_surface = surface;
        m_geometry = *geometry;
        m_targets.assign(frame.pictures.size(), nullptr);

        for (std::size_t index = 0; index < frame.steps.size(); ++index) {
            std::visit([this](const auto& step) { run(step); }, frame.steps[index]);
            for (std::size_t picture = 0; picture < m_targets.size(); ++picture)
                if (m_targets[picture] && frame.pictures[picture].last_step == index)
                    m_pool.give_back(*std::exchange(m_targets[picture], nullptr));
        }
        for (const auto* target : m_targets)
            if (target)
                m_pool.give_back(*target);
        m_frame = nullptr;
    }

    void FramePainter::run(const PaintStep& step) {
        const auto& sheet = sheet_for(step.bounds);
        if (!sheet.is_valid())
            return;
        const auto height = static_cast<int>(sheet.height());
        for (int top = step.bounds.top; top < step.bounds.bottom; top += height) {
            const Region strip{step.bounds.left, top, step.bounds.right, std::min(top + height, step.bounds.bottom)};
            const auto is_seen = [&strip](const Batch& batch) { return batch.bounds.touches(strip); };
            if (std::ranges::none_of(step.batches,
                                     [&is_seen](const Batch& batch) { return !batch.is_mask && is_seen(batch); }))
                continue;

            const Region reach{strip.left, strip.top, strip.left + static_cast<int>(sheet.width()), strip.top + height};
            const u32 view = open_view("Ui", sheet.framebuffer(), sheet.width(), sheet.height(), reach, 0,
                                       ClearFlags::ColorDepth | ClearFlags::Stencil);
            for (const auto& batch : step.batches)
                if (is_seen(batch))
                    submit(batch, view, strip);

            copy(open_picture(step.onto), strip,
                 source_of(sheet.color_texture(), sheet.width(), sheet.height(), reach, 0), BlendMode::Premultiplied);
        }
    }

    void FramePainter::run(const BlurStep& step) {
        const auto& [region, level, last_step] = m_frame->pictures[static_cast<std::size_t>(step.into)];
        auto* into = target_of(step.into);
        if (!into)
            return;
        const auto format = level > 0 ? TextureFormat::RGBA16F : TextureFormat::RGBA8;
        const auto size_at = [&region](const int length, const u32 at) { return static_cast<u32>(length) >> at; };

        auto source = source_of(step.from);
        RenderTarget* smaller = nullptr;
        for (u32 at = level > 0 ? 1 : 0; at <= level; ++at) {
            auto* target = m_pool.take(size_at(region.width(), at), size_at(region.height(), at), format);
            if (!target)
                return;
            const u32 view = open_view("UiBlur", target->framebuffer(), target->width(), target->height(), region, at,
                                       ClearFlags::Color);
            copy(view, region, source, BlendMode::Opaque);
            source = source_of(target->color_texture(), target->width(), target->height(), region, at);
            if (smaller)
                m_pool.give_back(*smaller);
            smaller = target;
        }

        auto* across = m_pool.take(size_at(region.width(), level), size_at(region.height(), level), format);
        if (!across)
            return;
        const auto kernel = blur_kernel(step.sigma, level);
        const auto blur = [&](const RenderTarget& target, const Source& from, const Vector4& way) {
            const u32 view = open_view("UiBlur", target.framebuffer(), target.width(), target.height(), region, level,
                                       ClearFlags::Color);
            auto& gpu = m_ctx->gpu;
            gpu.set_uniform(m_uniforms.limits, &from.limits);
            gpu.set_uniform(m_uniforms.blur_way, &way);
            gpu.set_uniform(m_uniforms.blur_taps, kernel.taps.data(), static_cast<u16>(kernel.taps.size()));
            gpu.set_texture(m_uniforms.source, 0, from.texture);
            draw_quad(view, region, from.place, m_resources.program(BuiltinShader::UiBlur), BlendMode::Opaque);
        };
        blur(*across, source, {1.0f / static_cast<f32>(smaller->width()), 0.0f, 0.0f, 0.0f});
        blur(*into, source_of(across->color_texture(), across->width(), across->height(), region, level),
             {0.0f, 1.0f / static_cast<f32>(across->height()), 0.0f, 0.0f});
        m_pool.give_back(*smaller);
        m_pool.give_back(*across);
    }

    void FramePainter::submit(const Batch& batch, const u32 view, const Region& strip) {
        const Region area = batch.area.within(strip);
        if (area.is_empty())
            return;
        auto state = flat(BlendMode::Premultiplied);
        state.stencil = batch.stencil;
        state.color_write = !batch.is_mask;

        auto& gpu = m_ctx->gpu;
        const auto shader = use(batch.ink);
        gpu.set_scissor(static_cast<u16>(area.left - strip.left), static_cast<u16>(area.top - strip.top),
                        static_cast<u16>(area.width()), static_cast<u16>(area.height()));
        gpu.set_pipeline_state(state);
        gpu.set_uploaded_geometry(m_geometry, batch.first, batch.count);
        gpu.submit(view, shader);
    }

    Handle<graphics::Shader> FramePainter::use(const Ink& ink) {
        auto& gpu = m_ctx->gpu;
        if (const auto* texture = std::get_if<Handle<graphics::Texture>>(&ink)) {
            gpu.set_texture(m_uniforms.source, 0, texture->is_valid() ? *texture : m_white);
            return m_resources.program(BuiltinShader::Ui);
        }
        if (const auto* gradient = std::get_if<const Gradient*>(&ink)) {
            const auto& [settings, shape, colors, stops] = **gradient;
            gpu.set_uniform(m_uniforms.gradient, &settings);
            gpu.set_uniform(m_uniforms.gradient_shape, &shape);
            gpu.set_uniform(m_uniforms.gradient_colors, colors.data(), Gradient::MAX_STOPS);
            gpu.set_uniform(m_uniforms.gradient_stops, stops.data(), Gradient::MAX_STOPS);
            return m_resources.program(BuiltinShader::UiGradient);
        }
        if (const auto* shadow = std::get_if<const BoxShadow*>(&ink)) {
            const auto& [box, corners, edge, edge_corners, settings] = **shadow;
            gpu.set_uniform(m_uniforms.shadow, &settings);
            gpu.set_uniform(m_uniforms.shadow_box, &box);
            gpu.set_uniform(m_uniforms.shadow_corners, &corners);
            gpu.set_uniform(m_uniforms.shadow_edge, &edge);
            gpu.set_uniform(m_uniforms.shadow_edge_corners, &edge_corners);
            return m_resources.program(BuiltinShader::UiShadow);
        }

        const auto& stamp = std::get<Stamp>(ink);
        const auto& look = m_frame->looks[static_cast<std::size_t>(stamp.look)];
        const auto source = source_of(stamp.picture);
        const auto mask = look.mask >= 0 ? source_of(look.mask) : Source{m_white, {}, {}};
        const bool is_blurred = m_frame->pictures[static_cast<std::size_t>(stamp.picture)].level > 0;
        const Vector4 ways{look.is_opaque ? 1.0f : 0.0f, look.mask >= 0 ? 1.0f : 0.0f,
                           is_blurred ? 1.0f / 255.0f : 0.0f, 0.0f};
        gpu.set_texture(m_uniforms.source, 0, source.texture.is_valid() ? source.texture : m_white);
        gpu.set_texture(m_uniforms.mask, 1, mask.texture.is_valid() ? mask.texture : m_white);
        gpu.set_uniform(m_uniforms.place, &source.place);
        gpu.set_uniform(m_uniforms.limits, &source.limits);
        gpu.set_uniform(m_uniforms.mask_place, &mask.place);
        gpu.set_uniform(m_uniforms.mask_limits, &mask.limits);
        gpu.set_uniform(m_uniforms.look, look.color.rows.data(), static_cast<u16>(look.color.rows.size()));
        gpu.set_uniform(m_uniforms.ways, &ways);
        if (look.behind < 0)
            return m_resources.program(BuiltinShader::UiPicture);

        const auto behind = source_of(look.behind);
        const Vector4 behind_ways{static_cast<f32>(look.blend_mode), look.behind == Frame::SCREEN ? 1.0f : 0.0f, 0.0f,
                                  0.0f};
        gpu.set_texture(m_uniforms.behind, 2, behind.texture.is_valid() ? behind.texture : m_white);
        gpu.set_uniform(m_uniforms.behind_place, &behind.place);
        gpu.set_uniform(m_uniforms.behind_limits, &behind.limits);
        gpu.set_uniform(m_uniforms.behind_ways, &behind_ways);
        return m_resources.program(BuiltinShader::UiBlend);
    }

    u32 FramePainter::open_view(const char* name, const Handle<graphics::Framebuffer> framebuffer, const u32 width,
                                const u32 height, const Region& region, const u32 level, const ClearFlags clear) {
        auto& gpu = m_ctx->gpu;
        const u32 view = m_ctx->frame.views.acquire(name);
        gpu.set_view_framebuffer(view, framebuffer);
        gpu.set_view_rect(view, 0, 0, static_cast<u16>(width), static_cast<u16>(height));
        gpu.set_view_clear(view, clear, TRANSPARENT_BLACK, 1.0f, 0);
        gpu.keep_draw_order(view, true);

        const auto step = static_cast<f32>(1u << level);
        Matrix4 projection = Matrix4::identity();
        projection(0, 0) = 2.0f / (static_cast<f32>(width) * step);
        projection(1, 1) = -2.0f / (static_cast<f32>(height) * step);
        projection(3, 0) = -1.0f - static_cast<f32>(region.left) * projection(0, 0);
        projection(3, 1) = 1.0f - static_cast<f32>(region.top) * projection(1, 1);
        gpu.set_view_transform(view, Matrix4::identity(), projection);
        return view;
    }

    u32 FramePainter::open_picture(const int picture) {
        const auto& region = m_frame->pictures[static_cast<std::size_t>(picture)].region;
        if (picture == Frame::SCREEN)
            return open_view("UiCompose", m_surface.framebuffer, m_surface.width, m_surface.height, region, 0,
                             ClearFlags::None);
        const bool is_fresh = m_targets[static_cast<std::size_t>(picture)] == nullptr;
        const auto* target = target_of(picture);
        return open_view("UiCompose", target ? target->framebuffer() : Handle<graphics::Framebuffer>{},
                         target ? target->width() : 1, target ? target->height() : 1, region, 0,
                         is_fresh ? ClearFlags::Color : ClearFlags::None);
    }

    void FramePainter::copy(const u32 view, const Region& region, const Source& source, const BlendMode blend) {
        m_ctx->gpu.set_texture(m_uniforms.source, 0, source.texture);
        draw_quad(view, region, source.place, m_resources.program(BuiltinShader::Ui), blend);
    }

    void FramePainter::draw_quad(const u32 view, const Region& region, const Vector4& place,
                                 const Handle<graphics::Shader> shader, const BlendMode blend) {
        const auto corner = [&place](const int x, const int y) {
            const Rml::Vector2f at{static_cast<f32>(x), static_cast<f32>(y)};
            return Rml::Vertex{at, {255, 255, 255, 255}, {at.x * place.x + place.z, at.y * place.y + place.w}};
        };
        const std::array corners{corner(region.left, region.top),     corner(region.right, region.top),
                                 corner(region.right, region.bottom), corner(region.left, region.top),
                                 corner(region.right, region.bottom), corner(region.left, region.bottom)};
        auto& gpu = m_ctx->gpu;
        gpu.set_pipeline_state(flat(blend));
        gpu.set_transient_vertex_buffer(0, corners.data(), static_cast<u32>(corners.size()),
                                        graphics::VertexLayoutType::Ui);
        gpu.submit(view, shader);
    }

    RenderTarget& FramePainter::sheet_for(const Region& bounds) {
        const auto fit = [this](RenderTarget& sheet, const u32 width) -> RenderTarget& {
            if (!sheet.is_valid() || sheet.width() != width)
                sheet.create(m_device, width, SHEET_HEIGHT, {TextureFormat::RGBA8},
                             {.name = "Interface: sheet", .depth = true, .multisampled = true});
            return sheet;
        };
        if (bounds.width() <= static_cast<int>(SMALL_SHEET))
            return fit(m_small_sheet, SMALL_SHEET);
        const u32 width =
            (std::max(m_widest, static_cast<u32>(bounds.width())) + SHEET_STEP - 1) / SHEET_STEP * SHEET_STEP;
        return fit(m_wide_sheet, width);
    }

    RenderTarget* FramePainter::target_of(const int picture) {
        auto& target = m_targets[static_cast<std::size_t>(picture)];
        if (!target) {
            const auto& [region, level, last_step] = m_frame->pictures[static_cast<std::size_t>(picture)];
            target = m_pool.take(static_cast<u32>(region.width()) >> level, static_cast<u32>(region.height()) >> level,
                                 level > 0 ? TextureFormat::RGBA16F : TextureFormat::RGBA8);
        }
        return target;
    }

    FramePainter::Source FramePainter::source_of(const int picture) const {
        const auto& [region, level, last_step] = m_frame->pictures[static_cast<std::size_t>(picture)];
        if (picture == Frame::SCREEN)
            return source_of(m_surface.image, m_surface.width, m_surface.height, region, level);
        const auto* target = m_targets[static_cast<std::size_t>(picture)];
        if (!target)
            return {};
        return source_of(target->color_texture(), target->width(), target->height(), region, level);
    }

    FramePainter::Source FramePainter::source_of(const Handle<graphics::Texture> texture, const u32 width,
                                                 const u32 height, const Region& region, const u32 level) const {
        const auto step = static_cast<f32>(1u << level);
        const Vector2 texel{1.0f / static_cast<f32>(width), 1.0f / static_cast<f32>(height)};
        const Vector2 scale = texel / step;
        const Vector2 end{static_cast<f32>(region.width()) * scale.x, static_cast<f32>(region.height()) * scale.y};
        Source source{
            texture,
            {scale.x, scale.y, -static_cast<f32>(region.left) * scale.x, -static_cast<f32>(region.top) * scale.y},
            {texel.x * 0.5f, texel.y * 0.5f, end.x - texel.x * 0.5f, end.y - texel.y * 0.5f}};
        if (m_device.caps().origin_bottom_left) {
            source.place.y = -source.place.y;
            source.place.w = 1.0f - source.place.w;
            source.limits = {source.limits.x, 1.0f - source.limits.w, source.limits.z, 1.0f - source.limits.y};
        }
        return source;
    }

    void FramePainter::find_uniforms(graphics::DeviceContext& gpu) {
        if (m_uniforms.source.is_valid())
            return;
        using graphics::UniformType;
        const auto vectors = [&gpu](const char* name, const std::size_t count = 1) {
            return gpu.uniform(name, UniformType::Vec4, static_cast<u16>(count));
        };
        m_uniforms = {
            .source = gpu.uniform("s_src", UniformType::Sampler),
            .mask = gpu.uniform("s_mask", UniformType::Sampler),
            .behind = gpu.uniform("s_behind", UniformType::Sampler),
            .place = vectors("u_picturePlace"),
            .limits = vectors("u_pictureLimits"),
            .mask_place = vectors("u_maskPlace"),
            .mask_limits = vectors("u_maskLimits"),
            .look = vectors("u_look", 4),
            .ways = vectors("u_lookWays"),
            .behind_place = vectors("u_behindPlace"),
            .behind_limits = vectors("u_behindLimits"),
            .behind_ways = vectors("u_behindWays"),
            .blur_way = vectors("u_blurWay"),
            .blur_taps = vectors("u_blurTaps", BlurKernel::PAIRS + 1),
            .gradient = vectors("u_gradient"),
            .gradient_shape = vectors("u_gradientShape"),
            .gradient_colors = vectors("u_gradientColors", Gradient::MAX_STOPS),
            .gradient_stops = vectors("u_gradientStops", Gradient::MAX_STOPS),
            .shadow = vectors("u_shadow"),
            .shadow_box = vectors("u_shadowBox"),
            .shadow_corners = vectors("u_shadowCorners"),
            .shadow_edge = vectors("u_shadowEdge"),
            .shadow_edge_corners = vectors("u_shadowEdgeCorners"),
        };
    }
} // namespace star::ui
