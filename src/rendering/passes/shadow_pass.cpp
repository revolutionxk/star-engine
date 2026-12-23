#include "star/rendering/passes/shadow_pass.hpp"

#include <algorithm>
#include <cmath>

#include "star/graphics/device.hpp"
#include "star/graphics/device_context.hpp"
#include "star/rendering/render_scene.hpp"
#include "star/rendering/render_system.hpp"
#include "star/rendering/view_allocator.hpp"
#include "star/rendering/viewport.hpp"

namespace star::rendering {
    constexpr f32 SUN_SIZE = 0.53f;
    constexpr std::array<u32, 5> MOST_CASCADES{0, 2, 3, MAX_SHADOW_CASCADES, MAX_SHADOW_CASCADES};

    ShadowPass::ShadowPass(graphics::Device& device, RenderSystem& render_system)
        : m_device(device), m_render_system(render_system) {}

    void ShadowPass::compute_splits(const f32 near_plane, const f32 far_plane, const u32 count,
                                    std::array<f32, MAX_SHADOW_CASCADES + 1>& out) const {
        const f32 range_far = std::min(far_plane, std::max(near_plane + 1.0f, m_settings.max_distance));
        const f32 lambda = std::clamp(m_settings.split_lambda, 0.0f, 1.0f);

        out[0] = near_plane;
        for (u32 i = 1; i <= count; ++i) {
            const f32 ratio = static_cast<f32>(i) / static_cast<f32>(count);
            const f32 logarithmic = near_plane * std::pow(range_far / near_plane, ratio);
            const f32 uniform = near_plane + (range_far - near_plane) * ratio;
            out[i] = lambda * logarithmic + (1.0f - lambda) * uniform;
        }
    }

    RenderSystem::CascadeState ShadowPass::fit_cascade(const Viewport& viewport, const Vector3& light_dir,
                                                       const f32 split_near, const f32 split_far) const {
        const Matrix4 inv_view_proj = Matrix4::inverse(viewport.projection_matrix() * viewport.view_matrix());
        const bool homogeneous = m_device.caps().homogeneous_depth;

        const f32 near_z = homogeneous ? -1.0f : 0.0f;
        constexpr f32 far_z = 1.0f;

        std::array<Vector3, 8> corners{};
        u32 index = 0;
        for (i32 x = 0; x < 2; ++x) {
            for (i32 y = 0; y < 2; ++y) {
                for (i32 z = 0; z < 2; ++z) {
                    const Vector4 ndc{static_cast<f32>(x) * 2.0f - 1.0f, static_cast<f32>(y) * 2.0f - 1.0f,
                                      z == 0 ? near_z : far_z, 1.0f};
                    const Vector4 world = inv_view_proj * ndc;
                    corners[index++] = Vector3{world.x, world.y, world.z} / world.w;
                }
            }
        }

        const f32 total_near = viewport.near_plane();
        const f32 total_far = viewport.far_plane();
        const f32 range = std::max(total_far - total_near, 1e-4f);
        const f32 t_near = std::clamp((split_near - total_near) / range, 0.0f, 1.0f);
        const f32 t_far = std::clamp((split_far - total_near) / range, 0.0f, 1.0f);

        std::array<Vector3, 8> slice{};
        for (u32 i = 0; i < 4; ++i) {
            const Vector3 ray = corners[i * 2 + 1] - corners[i * 2];
            slice[i] = corners[i * 2] + ray * t_near;
            slice[i + 4] = corners[i * 2] + ray * t_far;
        }

        Vector3 center{0.0f, 0.0f, 0.0f};
        for (const Vector3& corner : slice) {
            center += corner;
        }
        center = center / 8.0f;

        f32 radius = 0.0f;
        for (const Vector3& corner : slice) {
            radius = std::max(radius, (corner - center).length());
        }
        radius = std::ceil(radius * 16.0f) / 16.0f;

        const auto size = static_cast<f32>(m_render_system.shadow_atlas().sun_size());
        const f32 texel_world = radius * 2.0f / size;

        const Vector3 up = std::abs(light_dir.y) > 0.99f ? Vector3{0.0f, 0.0f, 1.0f} : Vector3{0.0f, 1.0f, 0.0f};
        const Vector3 eye = center - light_dir * (radius * 2.0f);

        const Matrix4 light_view = Matrix4::look_at(eye, center, up);
        Matrix4 light_proj = Matrix4::orthographic(-radius, radius, -radius, radius, 0.0f, radius * 4.0f, homogeneous);

        const Matrix4 unsnapped = light_proj * light_view;
        const Vector4 origin = unsnapped * Vector4{0.0f, 0.0f, 0.0f, 1.0f};
        const f32 half_size = size * 0.5f;
        const f32 tx = origin.x * half_size;
        const f32 ty = origin.y * half_size;
        light_proj(3, 0) += (std::round(tx) - tx) / half_size;
        light_proj(3, 1) += (std::round(ty) - ty) / half_size;

        RenderSystem::CascadeState cascade;
        cascade.view_proj = light_proj * light_view;
        cascade.split_far = split_far;
        cascade.texel_world_size = texel_world;
        cascade.depth_range = std::max(radius * 4.0f, 1e-3f);
        return cascade;
    }

    void ShadowPass::draw_locals(const RenderContext& ctx) {
        if (m_locals_drawn_in == ctx.frame.frame_index)
            return;
        m_locals_drawn_in = ctx.frame.frame_index;
        for (const auto& shadow : m_render_system.shadow_atlas().locals()) {
            const u32 view = ctx.frame.views.acquire("LocalShadow");
            bind_tile(ctx.gpu, view, shadow.tile);
            m_render_system.draw_casters(ctx.gpu, view,
                                         {.view_proj = shadow.view_proj,
                                          .light = ctx.frame.scene->lights[shadow.light].position,
                                          .texel = shadow.texel_per_meter});
        }
    }

    void ShadowPass::bind_tile(graphics::DeviceContext& gpu, const u32 view, const ShadowTile& tile) const {
        gpu.set_view_framebuffer(view, m_target.framebuffer());
        gpu.set_view_rect(view, static_cast<u16>(tile.x), static_cast<u16>(tile.y), static_cast<u16>(tile.size),
                          static_cast<u16>(tile.size));
        gpu.set_view_clear(view, graphics::ClearFlags::Depth, 0, 1.0f, 0);
        gpu.touch(view);
    }

    void ShadowPass::render(const RenderContext& ctx) {
        m_render_system.set_shadow({});

        const Viewport* viewport = ctx.frame.viewport;
        const Detail detail = ctx.frame.quality.shadows;
        if (detail == Detail::Off || !ctx.frame.scene || !ctx.frame.scene->active || !viewport ||
            !viewport->has_camera())
            return;
        const auto& sun = m_render_system.sun();
        const auto& atlas = m_render_system.shadow_atlas();
        const bool has_sun = m_settings.enabled && sun.casts_shadow;
        if (!has_sun && atlas.locals().empty())
            return;

        if ((!m_target.is_valid() || m_target.width() != atlas.width() || m_target.height() != atlas.height()) &&
            !m_target.create(m_device, atlas.width(), atlas.height(), {},
                             {.name = "Shadows", .depth = true, .depth_format = graphics::TextureFormat::D16}))
            return;

        RenderSystem::ShadowState state{
            .map = m_target.depth_texture(),
            .bias = m_settings.depth_bias,
            .normal_bias = m_settings.normal_bias,
            .sun_spread = std::tan(
                radians(0.5f * (ctx.frame.scene->atmosphere ? ctx.frame.scene->atmosphere->sun_size : SUN_SIZE))),
            .visualize = m_settings.visualize_cascades,
        };

        draw_locals(ctx);
        if (has_sun) {
            state.cascade_count =
                std::clamp(m_settings.cascade_count, 1u, MOST_CASCADES[static_cast<std::size_t>(detail)]);
            std::array<f32, MAX_SHADOW_CASCADES + 1> splits{};
            compute_splits(viewport->near_plane(), viewport->far_plane(), state.cascade_count, splits);
            for (u32 i = 0; i < state.cascade_count; ++i) {
                state.cascades[i] = fit_cascade(*viewport, -sun.direction, splits[i], splits[i + 1]);
                const u32 view = ctx.frame.views.acquire("SunShadow");
                bind_tile(ctx.gpu, view, atlas.sun_tile(i));
                m_render_system.draw_casters(ctx.gpu, view,
                                             {.view_proj = state.cascades[i].view_proj,
                                              .texel = state.cascades[i].texel_world_size,
                                              .from_the_sun = true});
            }
        }
        m_render_system.set_shadow(state);
    }
} // namespace star::rendering
