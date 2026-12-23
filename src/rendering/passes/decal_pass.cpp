#include "star/rendering/passes/decal_pass.hpp"

#include <algorithm>
#include <cmath>
#include <tuple>

#include "star/graphics/device.hpp"
#include "star/rendering/frustum.hpp"
#include "star/rendering/fullscreen.hpp"
#include "star/rendering/passes/post_pass.hpp"
#include "star/rendering/render_scene.hpp"
#include "star/rendering/render_system.hpp"
#include "star/rendering/render_target.hpp"
#include "star/rendering/viewport.hpp"
#include "star/resources/material/material.hpp"
#include "star/resources/mesh/mesh.hpp"
#include "star/resources/resource_manager.hpp"

namespace star::rendering {
    using resources::BuiltinShader;

    constexpr u32 VECTORS_PER_INSTANCE = 4;
    constexpr u32 NOTHING_COVERED = 0x000000ff;
    constexpr f32 MOST_GLOW = 64.0f;
    constexpr f32 ANGLE_FADE = 12.0f;
    constexpr f32 DISTANCE_FADE = 0.8f;
    constexpr std::array<f32, 5> SMALLEST_PIXELS{0.0f, 8.0f, 4.0f, 2.0f, 1.0f};

    DecalPass::DecalPass(graphics::Device& device, resources::ResourceManager& resources, RenderSystem& render_system)
        : m_device(device), m_resources(resources), m_render_system(render_system),
          m_table(device, graphics::TextureFormat::RGBA32F, sizeof(Vector4), "Decal table") {}

    void DecalPass::resolve_uniforms(graphics::DeviceContext& gpu) {
        const auto sampler = [&gpu](const std::string_view name) {
            return gpu.uniform(name, graphics::UniformType::Sampler);
        };
        m_s_albedo = sampler("s_albedo");
        m_s_normal = sampler("s_normal");
        m_s_metal_rough = sampler("s_metalRough");
        m_s_depth = sampler("s_sceneDepth");
        m_s_geometry = sampler("s_sceneNormal");
        m_s_table = sampler("s_objects");
    }

    void DecalPass::write(const DecalSnapshot& decal, const resources::Material& material) {
        const auto& look = decal.look;
        const Vector3 size{std::max(look.size.x, 1e-3f), std::max(look.size.y, 1e-3f), std::max(look.size.z, 1e-3f)};
        const std::array axes{decal.rotation * Vector3{1.0f, 0.0f, 0.0f}, decal.rotation * Vector3{0.0f, 1.0f, 0.0f},
                              decal.rotation * Vector3{0.0f, 0.0f, 1.0f}};
        const Vector3 center = decal.position;
        const std::array x{axes[0].x, axes[1].x, axes[2].x};
        const std::array y{axes[0].y, axes[1].y, axes[2].y};
        const std::array z{axes[0].z, axes[1].z, axes[2].z};

        m_items.push_back({.material = &material,
                           .rows = {Vector4{x[0] * size.x, x[1] * size.y, x[2] * size.z, center.x},
                                    Vector4{y[0] * size.x, y[1] * size.y, y[2] * size.z, center.y},
                                    Vector4{z[0] * size.x, z[1] * size.y, z[2] * size.z, center.z}},
                           .center = center,
                           .radius = size.length() * 0.5f,
                           .seen_from = look.seen_from,
                           .index = static_cast<u32>(m_items.size())});

        for (const auto& [axis, length] : {std::pair{axes[0], size.x}, {axes[1], size.y}, {axes[2], size.z}})
            m_data.emplace_back(axis.x / length, axis.y / length, axis.z / length, -axis.dot(center) / length);
        const auto& tint = material.albedo_color;
        const bool has_relief = material.normal_texture.is_valid();
        const f32 steepest = radians(std::clamp(look.steepest, 1.0f, 89.0f));
        m_data.emplace_back(tint.x, tint.y, tint.z, tint.w * std::clamp(look.visibility(), 0.0f, 1.0f));
        m_data.emplace_back(material.metallic, material.roughness, has_relief ? material.normal_scale : 0.0f,
                            std::sqrt(std::clamp(look.glow / MOST_GLOW, 0.0f, 1.0f)));
        m_data.emplace_back(look.color, has_relief ? look.relief : 0.0f, look.glow > 0.0f ? 1.0f : look.finish, 0.0f);
        m_data.emplace_back(std::cos(steepest), std::cos(std::max(steepest - radians(ANGLE_FADE), 0.0f)), 0.0f, 0.0f);
    }

    void DecalPass::pre_render(const FrameContext& frame) {
        m_items.clear();
        m_data.clear();
        if (!frame.scene || frame.scene->decals.empty() || frame.quality.decals == Detail::Off)
            return;
        std::vector<const DecalSnapshot*> decals;
        decals.reserve(frame.scene->decals.size());
        for (const auto& decal : frame.scene->decals)
            decals.push_back(&decal);
        std::ranges::stable_sort(
            decals, {}, [](const DecalSnapshot* decal) { return std::tuple{decal->look.order, -decal->look.age}; });
        const auto* plain = m_resources.get(m_resources.default_material());
        for (const auto* decal : decals) {
            const auto* material = m_resources.get(decal->material);
            write(*decal, material ? *material : *plain);
        }
        m_table.upload(m_data);
    }

    std::vector<DecalPass::Seen> DecalPass::seen_by(const Viewport& viewport, const Detail detail) const {
        const auto& projection = viewport.projection_matrix();
        const auto frustum = Frustum::extract(projection * viewport.view_matrix(), m_device.caps().homogeneous_depth);
        const f32 pixels = projection(1, 1) * static_cast<f32>(viewport.render_height());
        std::vector<Seen> seen;
        for (const auto& item : m_items) {
            const f32 away = item.center.distance_to(viewport.camera_position());
            const Vector3 reach{item.radius, item.radius, item.radius};
            if (item.radius * pixels < SMALLEST_PIXELS[static_cast<std::size_t>(detail)] * away ||
                (item.seen_from > 0.0f && away >= item.seen_from) ||
                !frustum.intersects_aabb({item.center - reach, item.center + reach}))
                continue;
            const f32 first = item.seen_from * DISTANCE_FADE;
            seen.push_back({&item, item.seen_from > 0.0f && away > first
                                       ? (item.seen_from - away) / (item.seen_from - first)
                                       : 1.0f});
        }
        return seen;
    }

    void DecalPass::bind(graphics::DeviceContext& gpu, const Viewport& viewport,
                         const resources::Material& material) const {
        using graphics::Sampling;
        const auto white = m_resources.get(m_resources.white_texture())->handle;
        const auto bind_image = [&](const graphics::UniformId sampler, const u8 stage,
                                    const Handle<resources::Texture> texture) {
            const auto* image = m_resources.get(texture);
            gpu.set_texture(sampler, stage, image && image->handle.is_valid() ? image->handle : white);
        };
        bind_image(m_s_albedo, 0, material.albedo_texture);
        bind_image(m_s_normal, 1, material.normal_texture);
        bind_image(m_s_metal_rough, 2, material.metallic_roughness_texture);
        gpu.set_texture(m_s_depth, 5, viewport.hdr_depth_texture(), Sampling::Point);
        gpu.set_texture(m_s_geometry, 6, viewport.hdr_normal_texture(), Sampling::Point);
        gpu.set_texture(m_s_table, 12, m_table.handle(), Sampling::Point);
    }

    void DecalPass::render(const RenderContext& ctx) {
        auto* viewport = ctx.frame.viewport;
        const auto detail = ctx.frame.quality.decals;
        if (m_items.empty() || !viewport || !viewport->has_camera() || viewport->mode() == ViewMode::Wireframe)
            return;
        const auto seen = seen_by(*viewport, detail);
        const auto shader = m_resources.program(BuiltinShader::Decal);
        if (seen.empty() || !shader.is_valid())
            return;
        auto& images = viewport->resources();
        const auto* target = images.target(resource_names::DECALS, viewport->render_width(), viewport->render_height(),
                                           graphics::TextureFormat::RGBA8, false, decal_layers(detail));
        if (!target)
            return;

        auto& gpu = ctx.gpu;
        if (!m_s_albedo.is_valid())
            resolve_uniforms(gpu);
        bind_target(gpu, ctx.view_id, *target);
        gpu.set_view_clear(ctx.view_id, graphics::ClearFlags::Color, NOTHING_COVERED, 1.0f, 0);
        gpu.set_view_transform(ctx.view_id, viewport->view_matrix(), viewport->projection_matrix());
        gpu.keep_draw_order(ctx.view_id, true);
        gpu.touch(ctx.view_id);
        m_render_system.describe_view(gpu, ctx.view_id, *viewport);

        const auto* cube = m_resources.get(m_resources.cube_mesh());
        for (std::size_t begin = 0, end = 0; begin < seen.size(); begin = end) {
            const auto* material = seen[begin].item->material;
            m_instances.clear();
            for (end = begin; end < seen.size() && seen[end].item->material == material; ++end) {
                const auto& [item, opacity] = seen[end];
                m_instances.insert(m_instances.end(), item->rows.begin(), item->rows.end());
                m_instances.emplace_back(static_cast<f32>(item->index), opacity, 0.0f, 0.0f);
            }
            if (!gpu.has_room_for(shader) || !gpu.set_instances(m_instances, VECTORS_PER_INSTANCE))
                continue;
            gpu.set_pipeline_state({.blend_mode = graphics::BlendMode::Covering,
                                    .cull = graphics::CullMode::Front,
                                    .depth_test = graphics::DepthTest::None,
                                    .depth_write = false});
            gpu.set_vertex_buffer(0, cube->vertex_buffer);
            gpu.set_index_buffer(cube->index_buffer);
            bind(gpu, *viewport, *material);
            gpu.submit(ctx.view_id, shader);
        }
        images.publish(resource_names::DECALS, target->color_texture());
    }
} // namespace star::rendering
