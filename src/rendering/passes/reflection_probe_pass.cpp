#include "star/rendering/passes/reflection_probe_pass.hpp"

#include <algorithm>
#include <cmath>

#include "star/core/hash.hpp"
#include "star/ecs/components/camera.hpp"
#include "star/ecs/components/transform.hpp"
#include "star/graphics/device.hpp"
#include "star/rendering/fullscreen.hpp"
#include "star/rendering/render_scene.hpp"
#include "star/rendering/view_allocator.hpp"
#include "star/resources/material/material.hpp"
#include "star/resources/resource_manager.hpp"
#include "star/resources/shader/builtin_shaders.hpp"

namespace star::rendering {
    constexpr u32 BOUNCES = 2;
    constexpr u32 FRAMES_OF_REST = 20;
    constexpr f32 NEAREST = 0.05f;
    constexpr f32 FURTHEST = 1000.0f;

    static const std::array<Vector3, 6>& ways() {
        static const std::array<Vector3, 6> ways{
            Vector3::right(), Vector3::right() * -1.0f,  Vector3::up(),
            Vector3::down(),  Vector3{0.0f, 0.0f, 1.0f}, Vector3{0.0f, 0.0f, -1.0f}};
        return ways;
    }

    ReflectionProbePass::ReflectionProbePass(graphics::Device& device, resources::ResourceManager& resources,
                                             RenderSystem& render_system, EnvironmentAtlas& atlas)
        : m_device(device), m_resources(resources), m_render_system(render_system), m_atlas(atlas),
          m_viewport(device, ViewportOutput::Window, "Reflection face") {}

    u64 ReflectionProbePass::look_of(const RenderScene& scene) const {
        Hasher look;
        for (const auto& object : scene.renderables) {
            if (object.can_deform)
                continue;
            look.add(object.mesh);
            look.add(object.model_matrix);
            const auto* material = m_resources.get(object.material);
            if (!material)
                continue;
            look.add(material->albedo_color);
            look.add(material->emissive_color);
            look.add(material->emissive_strength);
            look.add(material->metallic);
            look.add(material->roughness);
            look.add(material->albedo_texture);
        }
        for (const auto& light : scene.lights) {
            look.add(light.type);
            look.add(light.position);
            look.add(light.direction);
            look.add(light.color);
            look.add(light.intensity);
            look.add(light.range);
            look.add(light.inner_cone_angle_deg);
            look.add(light.outer_cone_angle_deg);
        }
        look.add(m_render_system.environment().revision);
        look.add(m_render_system.environment().intensity);
        look.add(m_render_system.has_settled_light());
        return look.value();
    }

    bool ReflectionProbePass::choose_probe(const RenderScene& scene) {
        const auto count = std::min<std::size_t>(scene.reflection_probes.size(), MOST_REFLECTION_PROBES);
        if (m_slots.size() != count || m_seen_atlas != m_atlas.revision()) {
            m_seen_atlas = m_atlas.revision();
            m_slots.assign(count, {});
            m_is_capturing = false;
            m_rest = 0;
        }
        if (m_is_capturing || count == 0 || !m_atlas.texture().is_valid())
            return m_is_capturing;

        for (std::size_t i = 0; i < count; ++i) {
            Hasher place;
            place.add(scene.reflection_probes[i].eye);
            if (place.value() != m_slots[i].place)
                m_slots[i] = {.place = place.value()};
        }
        const auto is_waiting = [](const Slot& slot) { return slot.captures == 0; };
        const auto new_one = std::ranges::find_if(m_slots, is_waiting);
        if (new_one == m_slots.end() && m_rest > 0) {
            --m_rest;
            return false;
        }

        const u64 look = look_of(scene);
        for (auto& slot : m_slots)
            if (slot.captures > 0 && slot.look != look)
                slot.captures = std::min(slot.captures, 1u);
        const auto next =
            new_one != m_slots.end() ? new_one : std::ranges::min_element(m_slots, {}, [look](const Slot& slot) {
                return slot.look == look ? slot.captures : 0;
            });
        if (next->look == look && next->captures >= BOUNCES)
            return false;
        m_probe = static_cast<u32>(next - m_slots.begin());
        m_look = look;
        m_face = 0;
        m_is_capturing = true;
        return true;
    }

    Viewport* ReflectionProbePass::next_face(const RenderScene& scene) {
        if (!choose_probe(scene))
            return nullptr;
        const u32 side = m_atlas.width() / 2;
        m_viewport.resize(side, side);
        m_viewport.set_camera(
            {.fov_y = 90.0f, .near_plane = NEAREST, .far_plane = FURTHEST},
            {.position = scene.reflection_probes[m_probe].eye, .rotation = Quaternion::looking_along(ways()[m_face])});
        return &m_viewport;
    }

    void ReflectionProbePass::keep_face(const RenderContext& ctx) {
        auto& gpu = ctx.gpu;
        if (!m_post_params.is_valid()) {
            m_post_params = gpu.uniform("u_postParams", graphics::UniformType::Vec4);
            m_right = gpu.uniform("u_faceRight", graphics::UniformType::Vec4);
            m_up = gpu.uniform("u_faceUp", graphics::UniformType::Vec4);
            m_forward = gpu.uniform("u_faceForward", graphics::UniformType::Vec4);
            m_s_src = gpu.uniform("s_src", graphics::UniformType::Sampler);
        }
        const u32 width = m_atlas.width();
        if (m_panorama.width() != width &&
            !m_panorama.create(m_device, width, width / 2, {graphics::TextureFormat::RGBA16F},
                               {.name = "Reflection probe", .has_mips = true, .wrap = graphics::TextureWrap::Panorama}))
            return;

        const auto rotation = Quaternion::looking_along(ways()[m_face]);
        const auto axis = [&rotation](const Vector3& local) {
            const Vector3 way = rotation * local;
            return Vector4{way.x, way.y, way.z, 0.0f};
        };
        const Vector4 post{flip_v(m_device), 0.0f, 0.0f, 0.0f};
        const Vector4 right = axis({1.0f, 0.0f, 0.0f});
        const Vector4 up = axis({0.0f, 1.0f, 0.0f});
        const Vector4 forward = axis({0.0f, 0.0f, -1.0f});
        bind_target(gpu, ctx.view_id, m_panorama, graphics::ClearFlags::None);
        gpu.set_uniform(m_post_params, &post);
        gpu.set_uniform(m_right, &right);
        gpu.set_uniform(m_up, &up);
        gpu.set_uniform(m_forward, &forward);
        gpu.set_texture(m_s_src, 0, m_viewport.hdr_color_texture());
        draw_fullscreen(gpu, ctx.view_id, m_resources.program(resources::BuiltinShader::PanoramaFace));

        if (++m_face < ways().size())
            return;
        m_atlas.bake_probe(ctx,
                           {.map = m_panorama.color_texture(),
                            .width = width,
                            .height = width / 2,
                            .max_mip = std::log2(static_cast<f32>(width))},
                           m_probe);
        auto& slot = m_slots[m_probe];
        slot.look = m_look;
        ++slot.captures;
        m_is_capturing = false;
        m_rest = FRAMES_OF_REST;
    }

    void ReflectionProbePass::render(const RenderContext& ctx) {
        std::vector<RenderSystem::ReflectionProbe> probes;
        const std::size_t count =
            ctx.frame.scene ? std::min(m_slots.size(), ctx.frame.scene->reflection_probes.size()) : 0;
        for (std::size_t i = 0; i < count; ++i) {
            if (m_slots[i].captures == 0 || m_seen_atlas != m_atlas.revision())
                continue;
            const auto& probe = ctx.frame.scene->reflection_probes[i];
            probes.push_back({probe.eye, probe.low, probe.high, probe.fade, probe.brightness,
                              EnvironmentAtlas::first_strip_of(static_cast<u32>(i))});
        }
        std::ranges::sort(probes, {}, [](const RenderSystem::ReflectionProbe& probe) {
            const Vector3 size = probe.high - probe.low;
            return size.x * size.y * size.z;
        });
        m_render_system.set_reflection_probes(std::move(probes));
    }
} // namespace star::rendering
