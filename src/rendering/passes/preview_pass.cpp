#include "star/rendering/passes/preview_pass.hpp"

#include <algorithm>
#include <array>
#include <utility>

#include "star/graphics/device.hpp"
#include "star/resources/mesh/mesh.hpp"
#include "star/resources/resource_manager.hpp"
#include "star/resources/shader/builtin_shaders.hpp"

namespace star::rendering {
    using graphics::TextureFormat;

    enum class Encoding : u8 {
        Encoded,
        Linear,
        Bright,
        SeenDepth,
        LightDepth
    };

    struct Corner {
        f32 x, y;
        u32 color;
        f32 u, v;
    };

    static Encoding encoding_of(const graphics::ResourceRecord& record) {
        switch (record.format) {
            case TextureFormat::RGBA16F:
            case TextureFormat::RGBA32F:
            case TextureFormat::RG11B10F:
                return Encoding::Bright;
            case TextureFormat::D32F:
            case TextureFormat::D24S8:
                return Encoding::SeenDepth;
            case TextureFormat::D16:
                return Encoding::LightDepth;
            default:
                return record.is_srgb ? Encoding::Linear : Encoding::Encoded;
        }
    }

    static bool has_one_channel(const TextureFormat format) {
        return format == TextureFormat::R8 || format == TextureFormat::R16F || format == TextureFormat::R32F;
    }

    static bool needs_points(const TextureFormat format) {
        return format == TextureFormat::R32F || format == TextureFormat::RG32F || format == TextureFormat::RGBA32F ||
               format == TextureFormat::D16 || format == TextureFormat::D24S8 || format == TextureFormat::D32F;
    }

    static f32 on_screen(const f32 pixel) {
        return pixel / static_cast<f32>(PreviewPass::SHEET_SIZE) * 2.0f - 1.0f;
    }

    void PreviewPass::show(std::vector<Preview> previews) {
        m_wanted = std::move(previews);
    }

    Handle<graphics::Texture> PreviewPass::sheet() {
        if (!m_sheet.is_valid())
            m_sheet.create(m_device, SHEET_SIZE, SHEET_SIZE, {TextureFormat::RGBA8},
                           {.name = "Previews", .depth = true});
        return m_sheet.color_texture();
    }

    void PreviewPass::render(const RenderContext& ctx) {
        if (!sheet().is_valid())
            return;
        auto& gpu = ctx.gpu;
        if (!m_source.is_valid()) {
            m_source = gpu.uniform("s_src", graphics::UniformType::Sampler);
            m_look = gpu.uniform("u_previewLook", graphics::UniformType::Vec4);
            m_unscale = gpu.uniform("u_previewUnscale", graphics::UniformType::Vec4);
        }
        gpu.set_view_framebuffer(ctx.view_id, m_sheet.framebuffer());
        gpu.set_view_rect(ctx.view_id, 0, 0, SHEET_SIZE, SHEET_SIZE);
        gpu.set_view_clear(ctx.view_id, graphics::ClearFlags::ColorDepth, 0x00000000, 1.0f, 0);
        gpu.set_view_transform(ctx.view_id, Matrix4::identity(), Matrix4::identity());
        gpu.touch(ctx.view_id);
        for (const auto& preview : m_wanted)
            preview.mesh.is_valid() ? draw_mesh(ctx, preview) : draw_texture(ctx, preview);
    }

    void PreviewPass::draw_texture(const RenderContext& ctx, const Preview& preview) const {
        const auto* record = m_device.inventory().texture(preview.texture);
        const bool is_own =
            preview.texture == m_sheet.color_texture().id || preview.texture == m_sheet.depth_texture().id;
        if (!record || is_own || record->depth > 1 || !record->is_readable)
            return;
        const f32 longest = static_cast<f32>(std::max(record->width, record->height));
        const f32 width = std::max(static_cast<f32>(preview.size * record->width) / longest, 1.0f);
        const f32 height = std::max(static_cast<f32>(preview.size * record->height) / longest, 1.0f);
        const f32 left = static_cast<f32>(preview.x) + (static_cast<f32>(preview.size) - width) * 0.5f;
        const f32 top = static_cast<f32>(preview.y) + (static_cast<f32>(preview.size) - height) * 0.5f;

        const bool starts_below = m_device.caps().origin_bottom_left;
        const f32 up = starts_below ? 1.0f : -1.0f;
        const bool is_drawn = record->kind == graphics::ResourceKind::Target;
        const f32 first = is_drawn && starts_below ? 1.0f : 0.0f;
        const f32 x0 = on_screen(left), x1 = on_screen(left + width);
        const f32 y0 = on_screen(top) * up, y1 = on_screen(top + height) * up;
        constexpr u32 white = 0xffffffff;
        const std::array corners{
            Corner{x0, y0, white, 0.0f, first},        Corner{x1, y0, white, 1.0f, first},
            Corner{x1, y1, white, 1.0f, 1.0f - first}, Corner{x0, y0, white, 0.0f, first},
            Corner{x1, y1, white, 1.0f, 1.0f - first}, Corner{x0, y1, white, 0.0f, 1.0f - first},
        };

        const auto channel = preview.channel == PreviewChannel::Color && has_one_channel(record->format)
                                 ? PreviewChannel::Red
                                 : preview.channel;
        const bool is_normal_map = record->format == TextureFormat::BC5 && channel == PreviewChannel::Color;
        const Vector4 look{static_cast<f32>(channel), static_cast<f32>(encoding_of(*record)),
                           is_normal_map ? 1.0f : 0.0f, 0.0f};
        auto& gpu = ctx.gpu;
        gpu.set_pipeline_state(
            {.cull = graphics::CullMode::None, .depth_test = graphics::DepthTest::Always, .depth_write = false});
        gpu.set_transient_vertex_buffer(0, corners.data(), static_cast<u32>(corners.size()),
                                        graphics::VertexLayoutType::Ui);
        gpu.set_uniform(m_look, &look);
        gpu.set_texture(m_source, 0, {preview.texture, 0},
                        needs_points(record->format) ? graphics::Sampling::Point : graphics::Sampling::AsCreated);
        gpu.submit(ctx.view_id, ctx.frame.resources.program(resources::BuiltinShader::Preview));
    }

    void PreviewPass::draw_mesh(const RenderContext& ctx, const Preview& preview) const {
        const auto* mesh = ctx.frame.resources.get(preview.mesh);
        if (!mesh || !mesh->index_buffer.is_valid())
            return;
        const f32 radius = std::max(mesh->bounds.half_extents().length(), 1e-5f);
        const f32 half = static_cast<f32>(preview.size) * 0.5f;
        const f32 up = m_device.caps().origin_bottom_left ? 1.0f : -1.0f;
        const f32 size = half / static_cast<f32>(SHEET_SIZE) * 2.0f / radius;
        const f32 depth = 0.45f / radius;
        const Vector3 middle{on_screen(static_cast<f32>(preview.x) + half),
                             on_screen(static_cast<f32>(preview.y) + half) * up, 0.5f};
        const auto turn = Quaternion::from_euler(radians(24.0f), radians(-34.0f), 0.0f);
        const auto place = Matrix4::translate(middle) * Matrix4::scale({size, -size * up, -depth}) *
                           Matrix4::from_quaternion(turn) * Matrix4::translate(mesh->bounds.center() * -1.0f);
        const Vector4 unscale{1.0f / size, -1.0f / size * up, -1.0f / depth, 0.0f};

        auto& gpu = ctx.gpu;
        gpu.set_pipeline_state({.cull = graphics::CullMode::None});
        gpu.set_transform(place);
        gpu.set_uniform(m_unscale, &unscale);
        gpu.set_vertex_buffer(0, mesh->vertex_buffer);
        gpu.set_index_buffer(mesh->index_buffer);
        gpu.submit(ctx.view_id, ctx.frame.resources.program(resources::BuiltinShader::PreviewMesh));
    }

    void PreviewPass::post_render(const FrameContext&) {
        m_wanted.clear();
    }
} // namespace star::rendering
