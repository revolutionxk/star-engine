#include "studio.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <utility>

#include "../core/gltf_import.hpp"
#include "star/animation/components/animator.hpp"
#include "star/core/job_system.hpp"
#include "star/core/text.hpp"
#include "star/ecs/world_transform.hpp"
#include "star/graphics/device.hpp"
#include "star/math/half.hpp"
#include "star/project/project.hpp"
#include "star/rendering/components/mesh_renderer.hpp"
#include "star/rendering/passes/glass_pass.hpp"
#include "star/rendering/passes/ibl_pass.hpp"
#include "star/rendering/passes/scene_passes.hpp"
#include "star/rendering/passes/shadow_pass.hpp"
#include "star/rendering/passes/ssao_pass.hpp"
#include "star/rendering/passes/taa_pass.hpp"
#include "star/rendering/passes/tonemap_pass.hpp"
#include "star/rendering/render_view.hpp"
#include "star/rendering/viewport.hpp"
#include "star/resources/import/gltf_importer.hpp"
#include "star/resources/material_asset.hpp"
#include "star/resources/texture/texture_store.hpp"
#include "star/scene/prefab.hpp"
#include "star/scene/prefab_library.hpp"

namespace star::editor {
    using rendering::Detail;
    using rendering::LightSnapshot;

    constexpr u32 LIGHT_WIDTH = 128;
    constexpr u32 LIGHT_HEIGHT = 64;
    constexpr u32 BACKDROP = 0x070709ff;
    constexpr f32 FIELD_OF_VIEW = 28.0f;
    constexpr f32 MARGIN = 1.08f;
    constexpr f32 PI = std::numbers::pi_v<f32>;
    constexpr f32 SUN_BRIGHTNESS = 2.2f;
    constexpr std::chrono::milliseconds TIME_TO_UPLOAD{3};
    constexpr u32 SIDES_TO_FIT = 12;
    static const Vector3 KEY_LIGHT = Vector3{-0.45f, 0.75f, 0.6f}.normalized();
    static const Vector3 RIM_LIGHT = Vector3{0.8f, 0.35f, -0.7f}.normalized();

    constexpr rendering::RenderQuality QUALITY{.shadows = Detail::Medium,
                                               .occlusion = Detail::Medium,
                                               .reflections = Detail::Off,
                                               .indirect_light = Detail::Off,
                                               .fog = Detail::Off,
                                               .clouds = Detail::Off,
                                               .particles = Detail::Off,
                                               .decals = Detail::Off,
                                               .depth_of_field = Detail::Off,
                                               .motion_blur = Detail::Off};

    static Vector3 light_from(const Vector3& direction) {
        const auto box = [&](const Vector3& place, const f32 width, const f32 brightness) {
            const f32 inside = std::clamp((direction.dot(place) - width) / (1.0f - width) * 3.0f, 0.0f, 1.0f);
            return brightness * inside * inside * (3.0f - 2.0f * inside);
        };
        const f32 up = direction.y * 0.5f + 0.5f;
        const f32 room = std::lerp(0.12f, 0.75f, up * up * (3.0f - 2.0f * up));
        const f32 key = box(KEY_LIGHT, 0.86f, 5.0f);
        const f32 rim = box(RIM_LIGHT, 0.9f, 4.0f);
        return {room + key + rim, room * 1.02f + key + rim, room * 1.08f + key * 0.97f + rim * 1.05f};
    }

    static resources::Texture studio_light() {
        resources::Texture light{.width = LIGHT_WIDTH,
                                 .height = LIGHT_HEIGHT,
                                 .format = graphics::TextureFormat::RGBA16F,
                                 .use = resources::TextureUse::Environment};
        light.mip_levels = 0;
        u32 width = LIGHT_WIDTH;
        u32 height = LIGHT_HEIGHT;
        while (true) {
            ++light.mip_levels;
            for (u32 y = 0; y < height; ++y)
                for (u32 x = 0; x < width; ++x) {
                    const f32 across = ((static_cast<f32>(x) + 0.5f) / static_cast<f32>(width) - 0.5f) * 2.0f * PI;
                    const f32 down = (static_cast<f32>(y) + 0.5f) / static_cast<f32>(height) * PI;
                    const auto color = light_from(
                        {std::cos(across) * std::sin(down), std::cos(down), std::sin(across) * std::sin(down)});
                    const std::array halves{math::to_half(color.x), math::to_half(color.y), math::to_half(color.z),
                                            math::to_half(1.0f)};
                    const auto* bytes = reinterpret_cast<const u8*>(halves.data());
                    light.pixels.insert(light.pixels.end(), bytes, bytes + sizeof(halves));
                }
            if (width == 1 && height == 1)
                return light;
            width = std::max(width / 2, 1u);
            height = std::max(height / 2, 1u);
        }
    }

    static bool is_model(const std::filesystem::path& file) {
        const auto extension = lowercase(file.extension().string());
        return extension == ".glb" || extension == ".gltf";
    }

    bool Studio::can_show(const std::filesystem::path& file) {
        const auto extension = lowercase(file.extension().string());
        return is_model(file) || extension == project::layout::PREFAB_EXTENSION ||
               extension == project::layout::MATERIAL_EXTENSION;
    }

    Studio::Studio(graphics::Device& device, JobSystem& jobs, rendering::Viewport& viewport, Settings settings)
        : m_device(device), m_jobs(jobs), m_viewport(viewport), m_settings(std::move(settings)), m_resources(device),
          m_system(device, m_resources, &jobs), m_scene("Studio"),
          m_light(m_resources.add("__studio", studio_light())) {
        m_resources.work_with(jobs);
        m_resources.compile_shaders_aside();
        m_resources.set_largest_texture(m_settings.largest_texture);
        m_extractor.set_resource_manager(&m_resources);
        m_scene.prefabs().use(m_resources);

        m_look.auto_exposure_enabled = false;
        m_look.bloom_enabled = false;
        m_look.ssr_enabled = false;
        m_look.taa_enabled = m_settings.is_moving;
        m_look.ssao_radius = 0.25f;
        m_system.set_quality(QUALITY);

        using namespace rendering;
        m_graph.add_pass(std::make_unique<IblPass>(device, m_resources, m_system));
        auto shadows = std::make_unique<ShadowPass>(device, m_system);
        shadows->set_settings({.depth_bias = 0.01f, .max_distance = 12.0f, .cascade_count = 1});
        m_graph.add_pass(std::move(shadows));
        m_graph.add_pass(std::make_unique<GeometryPass>(m_system));
        m_graph.add_pass(std::make_unique<HalfDepthPass>(device, m_resources, m_look, m_system));
        m_graph.add_pass(std::make_unique<SsaoPass>(device, m_resources, m_look, m_system));
        m_graph.add_pass(std::make_unique<OpaquePass>(m_system));
        m_graph.add_pass(std::make_unique<GlassPass>(device, m_resources, m_look, m_system));
        m_graph.add_pass(std::make_unique<TransparentPass>(m_system));
        m_graph.add_pass(std::make_unique<TaaPass>(device, m_resources, m_look, m_system));
        m_graph.add_pass(std::make_unique<TonemapPass>(device, m_resources, m_look));
        m_graph.add_pass(std::make_unique<FxaaPass>(device, m_resources, m_look));
    }

    Studio::~Studio() = default;

    void Studio::show(const std::filesystem::path& file) {
        if (m_shown.is_valid())
            m_shown.destroy();
        m_shown = {};
        m_animated = {};
        m_clip.clear();
        m_facts = {};
        m_problem.clear();
        m_parsing.reset();
        m_loading.reset();
        m_viewport.forget_history();
        m_state = State::Loading;

        m_asset.clear();
        if (is_model(file)) {
            m_resources.set_asset_root({});
            m_has_project_assets = false;
            m_parsing = std::make_shared<Parsing>();
            const auto textures = resources::TextureStore::of_project(m_settings.project, m_device.caps().block_family);
            m_jobs.dispatch_aside([parsing = m_parsing, file, textures] {
                parsing->model = resources::parse_gltf(file, file.filename().string(), &textures);
                parsing->is_done.store(true, std::memory_order_release);
            });
            return;
        }
        if (!std::exchange(m_has_project_assets, true))
            m_resources.set_asset_root(m_settings.project);
        m_asset = file.lexically_relative(m_settings.project).generic_string();
        const auto* key = file.extension() == project::layout::PREFAB_EXTENSION ? "prefab" : "material";
        m_loading = std::make_unique<scene::SceneLoading>(
            m_resources, [document = nlohmann::json{{key, resources::AssetId{.name = m_asset}}}] { return document; });
    }

    bool Studio::has_all_shaders() {
        static_cast<void>(m_resources.collect_shaders());
        return m_resources.shaders_on_the_way().empty();
    }

    void Studio::fail_with(std::string problem) {
        m_problem = std::move(problem);
        m_state = State::Failed;
    }

    void Studio::count(const resources::RawModel& model) {
        for (const auto& mesh : model.meshes) {
            m_facts.triangles += static_cast<u32>(mesh.indices.size() / 3);
            m_facts.vertices += static_cast<u32>(mesh.vertices.size());
        }
        m_facts.meshes = static_cast<u32>(model.meshes.size());
        m_facts.materials = static_cast<u32>(model.materials.size());
        m_facts.textures = static_cast<u32>(model.textures.size());
        for (const auto& rig : model.rigs) {
            m_facts.joints += static_cast<u32>(rig.joints.size());
            for (const auto& clip : rig.clips)
                m_facts.clips.push_back(clip.name);
        }
    }

    void Studio::collect_model() {
        if (!m_parsing->is_done.load(std::memory_order_acquire))
            return;
        auto raw = std::move(std::exchange(m_parsing, nullptr)->model);
        if (!raw)
            return fail_with(describe(raw.error()));
        raw->source_path.clear();
        count(*raw);
        place(instantiate_model(m_scene, resources::upload_gltf(m_resources, *raw), m_scene.root()));
    }

    void Studio::collect_document() {
        if (m_loading) {
            m_loading->update(TIME_TO_UPLOAD);
            if (!m_loading->is_ready())
                return;
            m_loading.reset();
        }
        if (m_asset.ends_with(project::layout::MATERIAL_EXTENSION))
            return place_material(m_asset);
        const auto prefab = scene::spawn_prefab(m_scene, {.name = m_asset}, m_scene.root());
        if (!prefab)
            return fail_with(describe(prefab.error()));
        place(*prefab);
    }

    void Studio::place_material(const std::string& name) {
        const auto material = m_resources.load_material({.name = name});
        if (!material)
            return fail_with(describe(material.error()));
        auto ball = m_scene.create_entity("Ball");
        ball.set<components::Transform>({});
        ball.set<components::MeshRenderer>({.mesh = m_resources.sphere_mesh(), .material = *material});
        place(ball);
    }

    void Studio::wear(const nlohmann::json& material) {
        if (m_state != State::Ready || !m_asset.ends_with(project::layout::MATERIAL_EXTENSION))
            return;
        if (auto* worn = m_resources.get(m_resources.find<resources::Material>(m_asset)))
            *worn = resources::material_from_json(material, m_resources);
    }

    AABB Studio::bounds() {
        m_scene.update(0.0f);
        m_extractor.extract(m_scene, m_drawn);
        AABB all;
        for (const auto& renderable : m_drawn.renderables)
            if (renderable.has_bounds)
                all.expand(renderable.bounds.transformed(renderable.model_matrix));
        return all;
    }

    void Studio::place(const ecs::Entity& entity) {
        m_shown = entity;
        m_scene.world().each<const components::Animator>([this](const ecs::Entity& holder, const auto&) {
            if (!m_animated.is_valid())
                m_animated = holder;
        });
        if (!m_facts.clips.empty())
            play({});
        else
            m_animations.update(m_scene.world(), m_resources, 0.0f);
        const auto around = bounds();
        if (!around.is_valid())
            return fail_with("There is nothing to see in it");
        m_facts.size = around.extents();
        fit(around);
    }

    static Vector3 away_from(const f32 yaw, const f32 pitch) {
        return {std::sin(yaw) * std::cos(pitch), std::sin(pitch), std::cos(yaw) * std::cos(pitch)};
    }

    f32 Studio::distance_to_fit(const AABB& box) const {
        const f32 tall = std::tan(radians(FIELD_OF_VIEW) * 0.5f);
        const f32 wide = tall * m_viewport.aspect_ratio();
        const StudioCamera start;
        f32 distance = 0.0f;
        for (u32 side = 0; side < (m_settings.is_moving ? SIDES_TO_FIT : 1); ++side) {
            const f32 turn = static_cast<f32>(side) / static_cast<f32>(SIDES_TO_FIT) * 2.0f * PI;
            const auto away = away_from(start.yaw + turn, start.pitch);
            const auto right = Vector3::up().cross(away).normalized();
            const auto up = away.cross(right);
            for (u32 corner = 0; corner < 8; ++corner) {
                const Vector3 place{(corner & 1) != 0 ? box.max.x : box.min.x,
                                    (corner & 2) != 0 ? box.max.y : box.min.y,
                                    (corner & 4) != 0 ? box.max.z : box.min.z};
                const f32 aside = std::max(std::abs(place.dot(right)) / wide, std::abs(place.dot(up)) / tall);
                distance = std::max(distance, aside + place.dot(away));
            }
        }
        return distance * MARGIN;
    }

    void Studio::fit(const AABB& around) {
        const bool is_ball = m_asset.ends_with(project::layout::MATERIAL_EXTENSION);
        const f32 radius = std::max(is_ball ? around.half_extents().x : around.half_extents().length(), 1e-5f);
        auto place = *m_shown.get<components::Transform>();
        place.position = (place.position - around.center()) / radius;
        place.scale = place.scale / radius;
        m_shown.set(place);
        const auto half = around.half_extents() / radius;
        m_distance = is_ball ? MARGIN / std::sin(radians(FIELD_OF_VIEW) * 0.5f) : distance_to_fit({half * -1.0f, half});
    }

    void Studio::play(const std::string& clip) {
        if (!m_animated.is_valid())
            return;
        m_clip = clip;
        auto animator = *m_animated.get<components::Animator>();
        animator.clip = clip;
        animator.time = 0.0f;
        animator.fade = 0.0f;
        m_animated.set(animator);
        m_animations.update(m_scene.world(), m_resources, 0.0f);
    }

    void Studio::update(const f32 delta_time) {
        if (m_state == State::Loading && m_shown.is_valid()) {
            if (has_all_shaders())
                m_state = State::Ready;
        } else if (m_state == State::Loading) {
            m_parsing ? collect_model() : collect_document();
        }
        if (m_state != State::Ready)
            return;
        m_passed = delta_time;
        if (is_animated())
            m_animations.update(m_scene.world(), m_resources, delta_time);
        m_scene.update(delta_time);
    }

    void Studio::aim(const StudioCamera& camera) {
        const auto away = away_from(camera.yaw, camera.pitch);
        const f32 distance = m_distance * camera.distance;
        m_lens.fov_y = FIELD_OF_VIEW;
        m_lens.near_plane = std::max(distance - 1.5f, 0.02f);
        m_lens.far_plane = distance + 3.0f;
        m_eye.position = away * distance;
        m_eye.rotation = Quaternion::looking_along(away * -1.0f);
        m_viewport.set_camera(m_lens, m_eye);
    }

    void Studio::draw(const rendering::FrameContext& frame, graphics::DeviceContext& gpu, const StudioCamera& camera) {
        if (m_state != State::Ready)
            return;
        m_extractor.extract(m_scene, m_drawn);
        m_drawn.lights.push_back({.type = LightSnapshot::Type::Directional,
                                  .direction = KEY_LIGHT * -1.0f,
                                  .intensity = SUN_BRIGHTNESS,
                                  .cast_shadows = true});
        m_system.set_environment(m_light, 1.0f);

        const rendering::RenderView view{.viewport = &m_viewport, .camera = &m_lens, .camera_transform = &m_eye};
        const rendering::FrameContext own{.device = m_device,
                                          .resources = m_resources,
                                          .views = frame.views,
                                          .scene = &m_drawn,
                                          .viewport = &m_viewport,
                                          .view = &view,
                                          .delta_time = m_passed,
                                          .frame_index = frame.frame_index,
                                          .quality = QUALITY};
        m_graph.pre_render(own);
        m_viewport.set_background(BACKDROP);
        m_viewport.allocate();
        aim(camera);
        m_viewport.set_taa_enabled(m_look.taa_enabled);
        m_viewport.update_temporal();
        m_viewport.publish_targets();
        m_system.begin_frame(m_drawn, m_eye.position, m_passed);
        m_system.begin_view(m_viewport);
        m_graph.execute(rendering::PassScope::PerView, own, gpu);
        m_graph.post_render(own);
    }
} // namespace star::editor
