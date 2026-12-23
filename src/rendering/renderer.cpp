#include "star/rendering/renderer.hpp"

#include <algorithm>
#include <array>
#include <limits>
#include <utility>

#include "star/ecs/components/camera.hpp"
#include "star/ecs/components/transform.hpp"
#include "star/graphics/device.hpp"
#include "star/rendering/debug_renderer.hpp"
#include "star/rendering/particle_system.hpp"
#include "star/rendering/passes/atmosphere_pass.hpp"
#include "star/rendering/passes/auto_exposure_pass.hpp"
#include "star/rendering/passes/bloom_pass.hpp"
#include "star/rendering/passes/cloud_pass.hpp"
#include "star/rendering/passes/debug_render_pass.hpp"
#include "star/rendering/passes/decal_pass.hpp"
#include "star/rendering/passes/effect_pass.hpp"
#include "star/rendering/passes/fog_pass.hpp"
#include "star/rendering/passes/glass_pass.hpp"
#include "star/rendering/passes/ibl_pass.hpp"
#include "star/rendering/passes/indirect_light_pass.hpp"
#include "star/rendering/passes/lens_pass.hpp"
#include "star/rendering/passes/picking_pass.hpp"
#include "star/rendering/passes/preview_pass.hpp"
#include "star/rendering/passes/reflection_probe_pass.hpp"
#include "star/rendering/passes/scene_passes.hpp"
#include "star/rendering/passes/shadow_pass.hpp"
#include "star/rendering/passes/sky_render_pass.hpp"
#include "star/rendering/passes/ssao_pass.hpp"
#include "star/rendering/passes/ssr_pass.hpp"
#include "star/rendering/passes/taa_pass.hpp"
#include "star/rendering/passes/tonemap_pass.hpp"
#include "star/rendering/render_scene.hpp"
#include "star/rendering/render_system.hpp"
#include "star/rendering/viewport.hpp"
#include "star/resources/resource_manager.hpp"

namespace star::rendering {
    constexpr std::array<u32, 4> LARGEST_TEXTURES{1024, 2048, 4096, std::numeric_limits<u32>::max()};

    Renderer::Renderer(graphics::Device& device, resources::ResourceManager& resources, JobSystem& jobs)
        : m_device(device), m_resources(resources),
          m_view_allocator(std::make_unique<ViewAllocator>(*device.context())),
          m_render_system(std::make_unique<RenderSystem>(device, resources, &jobs)),
          m_debug_renderer(std::make_unique<DebugRenderer>(resources)),
          m_overlays(std::make_unique<DebugRenderer>(resources)),
          m_particles(std::make_unique<ParticleSystem>(device, resources, *m_render_system)) {
        add_pass(std::make_unique<AtmospherePass>(device, resources, *m_render_system));
        auto ibl = std::make_unique<IblPass>(device, resources, *m_render_system);
        auto& atlas = ibl->atlas();
        add_pass(std::move(ibl));
        add_pass(std::make_unique<ReflectionProbePass>(device, resources, *m_render_system, atlas));
        add_pass(std::make_unique<IndirectLightPass>(device, resources, *m_render_system, jobs));
        add_pass(std::make_unique<ShadowPass>(device, *m_render_system));
        add_pass(std::make_unique<GeometryPass>(*m_render_system));
        add_pass(std::make_unique<DecalPass>(device, resources, *m_render_system));
        add_pass(std::make_unique<HalfDepthPass>(device, resources, m_post_settings, *m_render_system));
        add_pass(std::make_unique<SsaoPass>(device, resources, m_post_settings, *m_render_system));
        add_pass(std::make_unique<SsrPass>(device, resources, m_post_settings, *m_render_system));
        add_pass(std::make_unique<FogPass>(device, resources, *m_render_system));
        add_pass(std::make_unique<FogSkyPass>(resources, *m_render_system));
        add_pass(std::make_unique<OpaquePass>(*m_render_system));
        add_pass(std::make_unique<CloudPass>(resources, *m_render_system));
        add_pass(std::make_unique<SkyRenderPass>(*m_render_system, resources));
        add_pass(std::make_unique<GlassPass>(device, resources, m_post_settings, *m_render_system));
        add_pass(std::make_unique<TransparentPass>(*m_render_system));
        add_pass(std::make_unique<ParticleStepPass>(*m_particles));
        add_pass(std::make_unique<ParticlePass>(*m_particles));
        add_pass(std::make_unique<EdgesPass>(*m_render_system));
        add_pass(std::make_unique<DebugRenderPass>(*m_debug_renderer, *m_overlays, m_post_settings));
        add_pass(std::make_unique<TaaPass>(device, resources, m_post_settings, *m_render_system));
        add_pass(std::make_unique<FocusPass>(device, resources, m_post_settings, *m_render_system));
        add_pass(std::make_unique<MotionBlurPass>(device, resources, m_post_settings, *m_render_system));
        for (const auto kind : {resources::ShaderKind::Effect, resources::ShaderKind::Grade})
            add_pass(std::make_unique<EffectPass>(device, resources, m_post_settings, *m_render_system, kind));
        add_pass(std::make_unique<AutoExposurePass>(device, resources, m_post_settings));
        add_pass(std::make_unique<BloomPass>(device, resources, m_post_settings));
        add_pass(std::make_unique<TonemapPass>(device, resources, m_post_settings));
        add_pass(std::make_unique<FxaaPass>(device, resources, m_post_settings));
        add_pass(std::make_unique<PickingPass>(device, *m_render_system));
        add_pass(std::make_unique<PreviewPass>(device));
    }

    Renderer::~Renderer() = default;

    void Renderer::render(const RenderScene* scene, const f32 delta_time) {
        if (scene)
            apply_settings(scene->settings);

        ++m_frame_index;
        m_view_allocator->begin_frame();
        const FrameContext frame{
            .device = m_device,
            .resources = m_resources,
            .views = *m_view_allocator,
            .scene = scene,
            .delta_time = delta_time,
            .frame_index = m_frame_index,
            .quality = m_quality,
        };

        auto& context = *m_device.context();
        m_graph.pre_render(frame);
        render_views(frame, context);
        context.end_frame();
        m_graph.post_render(frame);
    }

    void Renderer::apply_settings(const RenderSettings& settings) {
        m_post_settings = settings.post;
        m_post_settings.ssao_enabled &= m_quality.occlusion != Detail::Off;
        m_post_settings.ssr_enabled &= m_quality.reflections != Detail::Off;
        m_render_system->set_environment(settings.environment, settings.environment_intensity);
        if (auto* shadows = pass<ShadowPass>())
            shadows->set_settings(settings.shadows);
    }

    static PostProcessSettings untouched(PostProcessSettings settings) {
        settings.enabled = true;
        settings.exposure = 1.0f;
        settings.auto_exposure_enabled = false;
        settings.bloom_enabled = false;
        settings.taa_enabled = false;
        settings.tonemap = Tonemap::None;
        settings.effects.clear();
        return settings;
    }

    static Vector3 eye_of(const RenderView& view, const RenderScene* scene) {
        if (view.camera_transform)
            return view.camera_transform->position;
        return scene->primary_camera ? scene->primary_camera->position : Vector3{};
    }

    static void add_zones(const RenderScene& scene, const Vector3& eye, PostProcessSettings& settings) {
        auto zones = scene.image_zones;
        std::ranges::stable_sort(zones, {}, [](const ImageZoneSnapshot& zone) { return zone.look.order; });
        for (const auto& [center, look] : zones) {
            const auto away = eye - center;
            const Vector3 outside{std::max(std::abs(away.x) - look.size.x * 0.5f, 0.0f),
                                  std::max(std::abs(away.y) - look.size.y * 0.5f, 0.0f),
                                  std::max(std::abs(away.z) - look.size.z * 0.5f, 0.0f)};
            const f32 share =
                look.is_everywhere ? 1.0f : 1.0f - std::min(outside.length() / std::max(look.fade, 0.01f), 1.0f);
            if (share <= 0.0f)
                continue;
            settings.exposure *= std::lerp(1.0f, look.exposure, share);
            settings.bloom_intensity *= std::lerp(1.0f, look.bloom, share);
            settings.temperature += look.temperature * share;
            settings.tint += look.tint * share;
            settings.contrast *= std::lerp(1.0f, look.contrast, share);
            settings.saturation *= std::lerp(1.0f, look.saturation, share);
            settings.vignette = std::lerp(settings.vignette, 1.0f, look.vignette * share);
            if (look.color_table.is_valid()) {
                settings.zone_table = look.color_table;
                settings.zone_table_strength = look.color_table_strength * share;
            }
        }
    }

    bool Renderer::is_starting() const {
        const auto is_shown = [](const ViewEntry& entry) { return entry.view.enabled && entry.view.viewport; };
        return std::ranges::any_of(m_views, is_shown) && (!m_resources.are_programs_ready() || m_graph.is_starting());
    }

    bool Renderer::has_settled_light() const noexcept {
        return m_render_system->has_settled_light();
    }

    void Renderer::render_views(const FrameContext& frame, graphics::DeviceContext& context) {
        FrameContext global_frame = frame;
        for (const auto& [id, view] : m_views) {
            if (!view.enabled || !view.viewport || !m_resources.are_programs_ready())
                continue;

            const auto settings = m_post_settings;
            if (!shows_light(view.mode))
                m_post_settings = untouched(settings);
            else if (frame.scene)
                add_zones(*frame.scene, eye_of(view, frame.scene), m_post_settings);
            prepare_view(view, frame.scene);
            if (frame.scene && frame.scene->active) {
                if (!global_frame.viewport) {
                    m_render_system->begin_frame(*frame.scene, view.viewport->camera_position(), frame.delta_time);
                    if (!m_graph.is_starting())
                        draw_reflections(frame, context);
                }
                m_render_system->begin_view(*view.viewport);
            }
            FrameContext view_frame = frame;
            view_frame.viewport = view.viewport;
            view_frame.view = &view;
            m_graph.execute(PassScope::PerView, view_frame, context);
            m_post_settings = settings;

            if (!global_frame.viewport)
                global_frame.viewport = view.viewport;
        }
        m_graph.execute(PassScope::Global, global_frame, context);
    }

    void Renderer::prepare_view(const RenderView& view, const RenderScene* scene) const {
        Viewport& viewport = *view.viewport;
        viewport.set_mode(view.mode);
        viewport.set_render_scale(m_quality.render_scale);
        viewport.allocate();

        if (view.camera && view.camera_transform) {
            viewport.set_camera(*view.camera, *view.camera_transform);
        } else if (scene && scene->primary_camera.has_value()) {
            const auto& snapshot = *scene->primary_camera;

            components::Camera cam;
            cam.fov_y = snapshot.fov_y;
            cam.near_plane = snapshot.near_plane;
            cam.far_plane = snapshot.far_plane;
            cam.aspect_ratio = snapshot.aspect_ratio;

            components::Transform xf;
            xf.position = snapshot.position;
            xf.rotation = snapshot.rotation;
            xf.scale = snapshot.scale;

            viewport.set_camera(cam, xf);
        }

        viewport.set_taa_enabled(m_post_settings.enabled && m_post_settings.taa_enabled);
        viewport.update_temporal();
        publish_targets(viewport);
    }

    void Renderer::draw_reflections(const FrameContext& frame, graphics::DeviceContext& context) {
        auto* probes = pass<ReflectionProbePass>();
        auto* face = probes ? probes->next_face(*frame.scene) : nullptr;
        if (!face)
            return;

        const auto settings = std::exchange(m_post_settings, {.enabled = false});
        const RenderView view{.viewport = face, .is_capture = true};
        FrameContext face_frame = frame;
        face_frame.viewport = face;
        face_frame.view = &view;
        face_frame.quality.fog = Detail::Off;
        face_frame.quality.shadows = std::min(m_quality.shadows, Detail::Low);
        face->allocate();
        face->update_temporal();
        publish_targets(*face);
        m_render_system->begin_view(*face);
        m_graph.execute(PassScope::PerView, face_frame, context, LAST_SCENE_PRIORITY);
        probes->keep_face({face_frame, context, frame.views.acquire("ReflectionFace")});
        m_post_settings = settings;
    }

    void Renderer::publish_targets(Viewport& viewport) {
        auto& res = viewport.resources();
        res.begin_frame();
        res.publish(resource_names::HDR, viewport.hdr_color_texture());
        res.publish(resource_names::LIT, viewport.hdr_color_texture());
        res.publish(resource_names::NORMAL, viewport.hdr_normal_texture());
        res.publish(resource_names::VELOCITY, viewport.hdr_velocity_texture());
        res.publish(resource_names::DEPTH, viewport.hdr_depth_texture());
    }

    ViewId Renderer::add_view(const RenderView& view) {
        const ViewId id = m_next_view_id++;
        m_views.push_back({id, view});
        return id;
    }

    void Renderer::remove_view(const ViewId id) {
        std::erase_if(m_views, [id](const ViewEntry& entry) { return entry.id == id; });
    }

    RenderView* Renderer::view(const ViewId id) {
        for (auto& entry : m_views) {
            if (entry.id == id)
                return &entry.view;
        }
        return nullptr;
    }

    void Renderer::add_pass(std::unique_ptr<IRenderPass> pass) {
        m_graph.add_pass(std::move(pass));
    }

    void Renderer::remove_pass(const std::string_view name) {
        m_graph.remove_pass(name);
    }

    void Renderer::set_quality(const RenderQuality& quality) {
        if (quality == m_quality)
            return;
        m_quality = quality;
        m_render_system->set_quality(quality);
        m_resources.set_largest_texture(LARGEST_TEXTURES[static_cast<std::size_t>(quality.textures)]);
        for (const auto& [id, view] : m_views)
            if (view.viewport)
                view.viewport->forget_history();
    }

    void Renderer::resize(const u32 width, const u32 height) {
        m_graph.resize(width, height);
    }
} // namespace star::rendering
