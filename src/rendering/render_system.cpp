#include "star/rendering/render_system.hpp"

#include <algorithm>
#include <cmath>

#include "star/core/common.hpp"
#include "star/graphics/device.hpp"
#include "star/graphics/device_context.hpp"
#include "star/physics/water_waves.hpp"
#include "star/rendering/frustum.hpp"
#include "star/rendering/indirect/indirect_light.hpp"
#include "star/rendering/passes/decal_pass.hpp"
#include "star/rendering/passes/post_pass.hpp"
#include "star/rendering/render_scene.hpp"
#include "star/rendering/shader_inputs.hpp"
#include "star/rendering/viewport.hpp"
#include "star/resources/material/material.hpp"
#include "star/resources/mesh/mesh.hpp"
#include "star/resources/resource_manager.hpp"
#include "star/resources/shader/shader.hpp"

namespace star::rendering {
    using resources::ShaderPass;

    constexpr f32 EDGES_TOWARDS_THE_EYE = 0.001f;
    constexpr f32 WIDEST_INNER_ANGLE = 89.0f;
    constexpr f32 WIDEST_OUTER_ANGLE = 89.9f;
    constexpr f32 SMALLEST_ANGLE_GAP = 0.1f;
    constexpr u32 LIGHT_TEXELS = 4;
    constexpr u32 VECTORS_PER_INSTANCE = 4;
    constexpr u32 SHADOW_TEXELS = 5;
    constexpr Color3 NO_SUN_AMBIENT{0.036f, 0.044f, 0.056f};
    constexpr f32 NOISE_FRAMES = 64.0f;
    constexpr f32 TEXELS_PER_DEPTH_BIAS = 20.0f;

    struct ShadowDetail {
        u32 size;
        f32 taps;
        f32 search_taps;
    };

    constexpr std::array<ShadowDetail, 5> SHADOW_DETAILS{
        {{1024, 0.0f, 0.0f}, {1024, 5.0f, 4.0f}, {1536, 8.0f, 6.0f}, {2048, 12.0f, 8.0f}, {3072, 20.0f, 12.0f}}};

    struct ModelDetail {
        f32 error;
        f32 smallest;
    };

    constexpr std::array<ModelDetail, 4> MODEL_DETAILS{{{2.5f, 1.6f}, {1.5f, 1.0f}, {0.8f, 0.5f}, {0.4f, 0.0f}}};
    constexpr std::array<DrawList::GroundDetail, 4> GROUND_DETAILS{
        {{0.35f, 0.5f}, {0.65f, 0.75f}, {1.0f, 1.0f}, {1.0f, 1.4f}}};
    constexpr f32 CLARITY_LOSS = 0.69f;
    constexpr f32 SKY_LIGHT = 0.3f;
    constexpr f32 SHADOW_ERROR = 0.7f;
    constexpr f32 HIDER_SIZE = 0.05f;
    constexpr f32 HIDER_ERROR = 0.4f;
    constexpr u32 MOST_HIDING_INDICES = 12000 * 3;
    constexpr u32 LARGEST_HIDER = 3000 * 3;
    constexpr std::size_t WORTH_LOOKING = 40;
    constexpr u32 FRAMES_OF_REST = 8;

    enum SamplerStage : u8 {
        AlbedoStage,
        NormalStage,
        MetalRoughStage,
        EmissiveStage,
        OcclusionStage,
        ShadowStage,
        ShadowDepthStage,
        EnvironmentStage,
        DfgStage,
        AmbientOcclusionStage,
        ReflectionStage,
        FogStage,
        ObjectStage,
        LightStage,
        ProbeStage,
        DecalStage,
    };

    constexpr f32 FOG_START = 0.3f;

    static void upload_property(graphics::DeviceContext& gpu, const MaterialProperty& property) {
        const auto set_vector = [&](const Vector4& value) {
            gpu.set_uniform(gpu.uniform(property.name, graphics::UniformType::Vec4), &value);
        };
        if (const auto* number = std::get_if<f32>(&property.value))
            set_vector({*number, 0.0f, 0.0f, 0.0f});
        else if (const auto* vec2 = std::get_if<Vector2>(&property.value))
            set_vector({vec2->x, vec2->y, 0.0f, 0.0f});
        else if (const auto* vec3 = std::get_if<Vector3>(&property.value))
            set_vector({vec3->x, vec3->y, vec3->z, 0.0f});
        else if (const auto* vec4 = std::get_if<Vector4>(&property.value))
            set_vector(*vec4);
        else if (const auto* matrix = std::get_if<Matrix4>(&property.value))
            gpu.set_uniform(gpu.uniform(property.name, graphics::UniformType::Mat4), matrix);
        else if (const auto* texture = std::get_if<Handle<graphics::Texture>>(&property.value))
            gpu.set_texture(gpu.uniform(property.name, graphics::UniformType::Sampler), property.texture_stage,
                            *texture);
    }

    static bool is_see_through(const resources::Material& material) {
        return material.alpha_mode == resources::AlphaMode::Blend || material.transmission > 0.0f;
    }

    static LightBounds bounds_of(const LightSnapshot& light) {
        if (light.type == LightSnapshot::Type::Point || light.type == LightSnapshot::Type::Area)
            return {light.position, light.range};
        const f32 angle = radians(std::clamp(light.outer_cone_angle_deg, 1.0f, WIDEST_OUTER_ANGLE));
        if (angle > radians(45.0f))
            return {light.position + light.direction * (std::cos(angle) * light.range), std::sin(angle) * light.range};
        const f32 radius = light.range / (2.0f * std::cos(angle));
        return {light.position + light.direction * radius, radius};
    }

    RenderSystem::RenderSystem(graphics::Device& device, resources::ResourceManager& resource_manager, JobSystem* jobs)
        : m_device(device), m_resources(resource_manager), m_jobs(jobs), m_draws(device), m_clouds(device),
          m_no_decals(device.create_texture({.width = 1, .height = 1, .layers = 2, .name = "No decals"})) {}

    RenderSystem::~RenderSystem() {
        m_device.destroy_texture(m_no_decals);
    }

    void RenderSystem::set_environment(const Handle<resources::Texture> texture, const f32 intensity) {
        m_environment = {};
        if (const auto* map = m_resources.get(texture)) {
            m_environment = {
                .map = map->handle,
                .width = map->width,
                .height = map->height,
                .max_mip = static_cast<f32>(map->mip_levels - 1),
                .intensity = intensity,
            };
        }
    }

    void RenderSystem::add_light(const LightSnapshot& light, const u32 index) {
        const Vector3 color = Vector3{light.color.x, light.color.y, light.color.z} * std::max(light.intensity, 0.0f);
        const f32 range = std::max(light.range, 0.01f);

        Vector2 cone{0.0f, 1.0f};
        if (light.type == LightSnapshot::Type::Spot) {
            const f32 inner = std::clamp(light.inner_cone_angle_deg, 0.0f, WIDEST_INNER_ANGLE);
            const f32 outer = std::clamp(light.outer_cone_angle_deg, inner + SMALLEST_ANGLE_GAP, WIDEST_OUTER_ANGLE);
            const f32 edge = std::cos(radians(outer));
            cone.x = 1.0f / std::max(std::cos(radians(inner)) - edge, 1e-4f);
            cone.y = -edge * cone.x;
        }

        f32 turn = 0.0f;
        if (light.type == LightSnapshot::Type::Area) {
            const Vector3 above = std::abs(light.direction.y) < 0.99f ? Vector3::up() : Vector3::right();
            const auto across = above.cross(light.direction).normalized();
            cone = Vector2{light.width, light.height} * 0.5f;
            turn = std::atan2(light.right.dot(light.direction.cross(across)), light.right.dot(across));
        }

        const auto locals = m_shadow_atlas.locals();
        const auto shadow = std::ranges::find(locals, index, &LocalShadow::light);
        const bool is_shadowed = shadow != locals.end();

        m_light_data.emplace_back(light.position.x, light.position.y, light.position.z, 1.0f / (range * range));
        m_light_data.emplace_back(color.x, color.y, color.z, static_cast<f32>(light.type));
        m_light_data.emplace_back(light.direction.x, light.direction.y, light.direction.z,
                                  is_shadowed ? static_cast<f32>(shadow - locals.begin()) : -1.0f);
        m_light_data.emplace_back(cone.x, cone.y, is_shadowed ? shadow->texel_per_meter : 0.0f, turn);
    }

    void RenderSystem::collect_lights(const RenderScene& scene) {
        using Type = LightSnapshot::Type;
        m_light_data.clear();
        m_light_bounds.clear();
        m_directional_count = 0;
        m_sun = {};
        m_ambient = {0.0f, 0.0f, 0.0f};

        bool has_sun = false;
        for (u32 i = 0; i < scene.lights.size(); ++i) {
            const auto& light = scene.lights[i];
            if (light.type != Type::Directional)
                continue;
            const Color3 color{light.color.x, light.color.y, light.color.z};
            m_ambient = m_ambient + color * std::max(light.ambient_intensity, 0.0f);
            if (has_sun) {
                add_light(light, i);
                ++m_directional_count;
                continue;
            }
            has_sun = true;
            m_sun = {-light.direction.normalized(), color * std::max(light.intensity, 0.0f), light.cast_shadows};
        }
        if (!has_sun)
            m_ambient = NO_SUN_AMBIENT;

        for (u32 i = 0; i < scene.lights.size(); ++i) {
            const auto& light = scene.lights[i];
            if (light.type == Type::Directional || light.intensity <= 0.0f)
                continue;
            add_light(light, i);
            m_light_bounds.push_back(bounds_of(light));
        }

        const auto first_shadow = static_cast<f32>(m_light_data.size());
        for (std::size_t light = 0; light < m_light_data.size(); light += LIGHT_TEXELS)
            if (f32& shadow = m_light_data[light + 2].w; shadow >= 0.0f)
                shadow = first_shadow + shadow * static_cast<f32>(SHADOW_TEXELS);
        for (const auto& shadow : m_shadow_atlas.locals()) {
            const Matrix4 place = m_shadow_atlas.to_atlas(shadow.view_proj, shadow.tile, m_device.caps());
            for (u32 row = 0; row < 4; ++row)
                m_light_data.emplace_back(place(0, row), place(1, row), place(2, row), place(3, row));
            m_light_data.push_back(m_shadow_atlas.inside(shadow.tile, m_device.caps()));
        }
    }

    void RenderSystem::set_quality(const RenderQuality& quality) {
        m_quality = quality;
        m_shadow_atlas.set_sun_size(SHADOW_DETAILS[static_cast<std::size_t>(quality.shadows)].size);
    }

    void RenderSystem::begin_frame(const RenderScene& scene, const Vector3& eye, const f32 delta_time) {
        m_time = {m_time.x + delta_time, m_time.x, delta_time, 0.0f};
        const std::span<const LightSnapshot> lights = scene.lights;
        m_shadow_atlas.plan(m_quality.shadows == Detail::Off ? lights.first(0) : lights, eye,
                            m_device.caps().homogeneous_depth);
        collect_lights(scene);
        m_waters = scene.waters;
        m_clouds.update(scene.clouds, delta_time);
        m_clouds.add_shadows(m_light_data, eye, m_sun.direction);
        m_draws.build(scene, m_resources, eye, GROUND_DETAILS[static_cast<std::size_t>(m_quality.models)]);
    }

    bool RenderSystem::has_settled_light() const noexcept {
        return !m_indirect || m_indirect->probes().is_settled();
    }

    void RenderSystem::begin_view(Viewport& viewport) {
        const Matrix4 view_proj = viewport.projection_matrix() * viewport.view_matrix();
        m_draws.cull(Frustum::extract(view_proj, m_device.caps().homogeneous_depth), m_jobs, m_visible);

        const auto& detail = MODEL_DETAILS[static_cast<std::size_t>(m_quality.models)];
        const f32 pixels = viewport.projection_matrix()(1, 1) * static_cast<f32>(viewport.render_height()) * 0.5f;
        std::erase_if(m_visible, [&](const u32 i) {
            const auto& item = m_draws[i];
            return item.has_bounds &&
                   item.radius * pixels <
                       item.bounds.center().distance_to(viewport.camera_position()) * detail.smallest;
        });
        if (viewport.mode() != ViewMode::Wireframe && viewport.looks_for_hidden())
            hide_what_is_behind(viewport);

        m_opaque.clear();
        m_transparent.clear();
        for (const u32 i : m_visible)
            (is_see_through(*m_draws[i].material) ? m_transparent : m_opaque).push_back(i);
        m_has_glass = std::ranges::any_of(m_transparent,
                                          [this](const u32 i) { return m_draws[i].material->transmission > 0.0f; });

        const auto& eye = viewport.camera_position();
        const Sight sight{.eye = eye, .error_per_meter = detail.error / std::max(pixels, 1.0f)};
        m_levels.assign(m_draws.size(), 0);
        choose_levels(m_opaque, sight, {.pass = ShaderPass::Color, .masked_pass = ShaderPass::Color}, m_levels);
        choose_levels(m_transparent, sight, {.pass = ShaderPass::Color, .masked_pass = ShaderPass::Color}, m_levels);
        std::ranges::stable_sort(m_transparent, [&](const u32 a, const u32 b) {
            const auto& near_one = m_draws[b];
            const auto& far_one = m_draws[a];
            if (near_one.layer != far_one.layer)
                return far_one.layer < near_one.layer;
            return far_one.bounds.center().distance_squared_to(eye) > near_one.bounds.center().distance_squared_to(eye);
        });

        viewport.light_grid().build(m_light_data, m_light_bounds, m_directional_count, viewport.view_matrix(),
                                    viewport.projection_matrix());
    }

    void RenderSystem::hide_what_is_behind(Viewport& viewport) {
        const auto& eye = viewport.camera_position();
        const auto size_of = [&](const u32 i) {
            const auto& item = m_draws[i];
            return item.radius / std::max(item.bounds.center().distance_to(eye), item.radius);
        };
        m_hiders.clear();
        for (const u32 i : m_visible)
            if (m_draws[i].can_hide_others && size_of(i) > HIDER_SIZE)
                m_hiders.push_back(i);
        if (m_hiders.empty())
            return;
        std::ranges::sort(m_hiders, std::ranges::greater{}, size_of);

        const auto& projection = viewport.projection_matrix();
        const f32 pixels = projection(1, 1) * static_cast<f32>(OcclusionBuffer::HEIGHT) * 0.5f;
        m_occlusion.begin(projection * viewport.view_matrix(), viewport.near_plane());
        u32 drawn = 0;
        for (const u32 i : m_hiders) {
            const auto& item = m_draws[i];
            const f32 away = std::max(item.bounds.center().distance_to(eye) - item.radius, 0.0f);
            const auto level =
                item.mesh->level(item.mesh->coarse.level_within(HIDER_ERROR / pixels * away / item.scale));
            if (level.count > LARGEST_HIDER || drawn + level.count > MOST_HIDING_INDICES)
                continue;
            drawn += level.count;
            m_occlusion.draw(item.mesh->vertices, item.mesh->indices_of(level), item.rows, item.is_mirrored,
                             item.material->double_sided);
        }
        m_occlusion.finish();
        const auto before = m_visible.size();
        const auto hidden = std::erase_if(m_visible, [this](const u32 i) {
            const auto& item = m_draws[i];
            return item.has_bounds && m_occlusion.hides(item.bounds);
        });
        if (hidden * WORTH_LOOKING < before)
            viewport.rest_from_hidden(FRAMES_OF_REST);
    }

    void RenderSystem::choose_levels(std::vector<u32>& items, const Sight& sight, const Look& look,
                                     std::vector<u8>& levels) const {
        for (const u32 i : items) {
            const auto& item = m_draws[i];
            if (!item.has_bounds || item.mesh->coarse.levels.empty())
                continue;
            if (item.is_grass) {
                levels[i] = static_cast<u8>(item.mesh->coarse.level_within(item.away));
                continue;
            }
            const f32 away = std::max(item.bounds.center().distance_to(sight.eye) - item.radius, 0.0f);
            levels[i] = static_cast<u8>(
                item.mesh->coarse.level_within((sight.error + sight.error_per_meter * away) / item.scale));
        }
        for (auto begin = items.begin(); begin != items.end();) {
            const auto end = std::find_if(begin + 1, items.end(),
                                          [&, first = *begin](const u32 i) { return !same_batch(first, i, look); });
            std::stable_sort(begin, end, [&levels](const u32 a, const u32 b) { return levels[a] < levels[b]; });
            begin = end;
        }
    }

    void RenderSystem::describe_water(const Vector3& eye, ViewValues& values) const {
        const auto away_from = [&eye](const WaterSnapshot& water) {
            const f32 across = std::abs(eye.x - water.center.x) - water.look.size.x * 0.5f;
            const f32 down = std::abs(eye.z - water.center.z) - water.look.size.y * 0.5f;
            return std::max({across, down, 0.0f});
        };
        const auto nearest = std::ranges::min_element(m_waters, {}, away_from);
        if (nearest == m_waters.end())
            return;
        const auto& [center, look] = std::tie(nearest->center, nearest->look);
        const f32 time = look.shown_clock > 0.0f ? look.shown_clock : m_time.x;
        const f32 dimming = CLARITY_LOSS / std::max(look.clarity, 0.01f);
        values.water_area = {center.x, center.z, look.size.x * 0.5f, look.size.y * 0.5f};
        values.water_level = {center.y, dimming, time, std::min(look.ripples + look.wave_height, 1.0f)};

        const f32 level = center.y + physics::WaterWaves{look}.height_at({eye.x, eye.z}, time);
        if (away_from(*nearest) > 0.0f || eye.y >= level)
            return;
        const f32 light = (std::max(m_sun.direction.y, 0.0f) + SKY_LIGHT) * std::exp((eye.y - level) * dimming * 0.5f);
        values.underwater = {look.color.x * m_sun.color.x * light, look.color.y * m_sun.color.y * light,
                             look.color.z * m_sun.color.z * light, dimming};
    }

    ViewValues RenderSystem::values_of(const Viewport& viewport, const bool is_transparent) const {
        const auto& eye = viewport.camera_position();
        const auto width = static_cast<f32>(viewport.render_width());
        const auto height = static_cast<f32>(viewport.render_height());

        ViewValues values;
        values.eye = {eye.x, eye.y, eye.z,
                      viewport.taa_enabled() ? std::fmod(static_cast<f32>(viewport.taa_index()), NOISE_FRAMES) : 0.0f};
        values.screen = {width, height, 1.0f / width, 1.0f / height};
        values.time = m_time;
        values.quality = {static_cast<f32>(m_quality.shaders), 0.0f, 1.0f / width, 1.0f / height};
        values.view_proj_now = viewport.cur_view_proj();
        values.view_proj_before = viewport.prev_view_proj();
        values.world_to_view = viewport.view_matrix();
        const Matrix4& projection = viewport.projection_matrix();
        values.lens = {1.0f / projection(0, 0), 1.0f / projection(1, 1), projection(2, 2), projection(3, 2)};

        const auto& images = viewport.resources();
        values.sun_direction = {m_sun.direction.x, m_sun.direction.y, m_sun.direction.z, 0.0f};
        values.sun_color = {m_sun.color.x, m_sun.color.y, m_sun.color.z, static_cast<f32>(m_shadow.cascade_count)};
        values.light_grid = {viewport.light_grid().slices_per_octave(),
                             static_cast<f32>(viewport.light_grid().first_grid_texel()),
                             static_cast<f32>(m_directional_count), 0.0f};
        values.view_style = {
            !is_transparent && images.texture(resource_names::AO).is_valid() ? 1.0f : 0.0f,
            images.texture(is_transparent ? resource_names::BEHIND : resource_names::REFLECTIONS).is_valid() ? 1.0f
                                                                                                             : 0.0f,
            is_transparent ? 1.0f : 0.0f,
            m_shadow.visualize ? 1.0f : 0.0f,
        };
        values.view_mode.x =
            static_cast<f32>(viewport.mode() == ViewMode::LitWithEdges ? ViewMode::Lit : viewport.mode());

        if (!is_transparent && images.texture(resource_names::DECALS).is_valid())
            values.decals.x = static_cast<f32>(decal_layers(m_quality.decals));

        values.cloud_shadow = m_clouds.shadow_place();
        values.cloud_shadow_table = m_clouds.shadow_table();

        const auto& caps = m_device.caps();
        for (u32 i = 0; i < m_shadow.cascade_count; ++i) {
            const auto& cascade = m_shadow.cascades[i];
            const auto tile = m_shadow_atlas.sun_tile(i);
            values.cascades[i] = m_shadow_atlas.to_atlas(cascade.view_proj, tile, caps);
            values.cascade_tiles[i] = m_shadow_atlas.inside(tile, caps);
            values.cascade_spans[i] = {cascade.split_far, cascade.texel_world_size, cascade.depth_range,
                                       1.0f / (cascade.texel_world_size * static_cast<f32>(m_shadow_atlas.width()))};
        }
        values.shadow_style = {m_shadow.bias * TEXELS_PER_DEPTH_BIAS, m_shadow.normal_bias, m_shadow.sun_spread,
                               static_cast<f32>(m_shadow_atlas.width()) / static_cast<f32>(m_shadow_atlas.height())};
        const auto& [size, taps, search_taps] = SHADOW_DETAILS[static_cast<std::size_t>(m_quality.shadows)];
        values.detail = {viewport.taa_enabled() ? std::log2(viewport.render_scale()) : 0.0f,
                         1.0f / static_cast<f32>(m_shadow_atlas.width()), taps, search_taps};

        const bool has_environment = m_environment.map.is_valid() && m_ibl.is_valid();
        const std::size_t probes = m_ibl.is_valid() ? m_reflection_probes.size() : 0;
        values.probe_count.x = static_cast<f32>(probes);
        for (std::size_t i = 0; i < probes; ++i) {
            const auto& [eye, low, high, fade, brightness, first_strip] = m_reflection_probes[i];
            values.probe_eyes[i] = {eye.x, eye.y, eye.z, static_cast<f32>(first_strip)};
            values.probe_lows[i] = {low.x, low.y, low.z, 1.0f / std::max(fade, 0.01f)};
            values.probe_highs[i] = {high.x, high.y, high.z, brightness};
        }
        values.ambient_sky = {m_ambient.x, m_ambient.y, m_ambient.z, 0.0f};
        values.ambient_ground = values.ambient_sky * GROUND_SHARE;
        describe_water(eye, values);
        values.environment = {has_environment ? m_environment.intensity : 0.0f, static_cast<f32>(m_ibl.levels),
                              1.0f / static_cast<f32>(m_ibl.strips), m_ibl.strip_pad};
        if (m_indirect) {
            const auto& probes = m_indirect->probes();
            const auto& volumes = probes.volumes();
            for (std::size_t i = 0; i < volumes.size(); ++i) {
                const auto& volume = volumes[i];
                values.volume_places[i] = {volume.origin.x, volume.origin.y, volume.origin.z, volume.spacing};
                values.volume_counts[i] = {static_cast<f32>(volume.counts[0]), static_cast<f32>(volume.counts[1]),
                                           static_cast<f32>(volume.counts[2]), static_cast<f32>(volume.first_probe)};
                values.volume_looks[i] = {volume.brightness, probes.readiness(), 0.0f, 0.0f};
            }
            values.volume_style = {static_cast<f32>(volumes.size()), static_cast<f32>(m_indirect->atlas_height()),
                                   static_cast<f32>(m_indirect->distance_row()),
                                   static_cast<f32>(m_indirect->state_row())};
        }

        const f32 fog_distance = std::min(m_fog.distance, viewport.far_plane());
        values.fog_reach = {fog_distance, 1.0f / std::log2(std::max(fog_distance, 1.0f) / FOG_START), 0.0f, 0.0f};
        values.fog_size = {static_cast<f32>(m_fog.columns), static_cast<f32>(m_fog.rows),
                           static_cast<f32>(m_fog.slices), 0.0f};
        return values;
    }

    void RenderSystem::resolve_samplers(graphics::DeviceContext& gpu) {
        if (m_samplers.albedo.is_valid())
            return;
        const auto sampler = [&gpu](const std::string_view name) {
            return gpu.uniform(name, graphics::UniformType::Sampler);
        };
        m_samplers = {
            .albedo = sampler("s_albedo"),
            .normal = sampler("s_normal"),
            .metal_rough = sampler("s_metalRough"),
            .emissive = sampler("s_emissive"),
            .occlusion = sampler("s_occlusion"),
            .shadows = sampler("s_shadows"),
            .shadow_depth = sampler("s_shadowDepth"),
            .environment = sampler("s_environment"),
            .dfg = sampler("s_dfg"),
            .ambient_occlusion = sampler("s_ambientOcclusion"),
            .reflections = sampler("s_reflections"),
            .fog = sampler("s_fog"),
            .objects = sampler("s_objects"),
            .lights = sampler("s_lights"),
            .probes = sampler("s_probes"),
            .decals = sampler("s_decals"),
        };
    }

    Handle<graphics::Shader> RenderSystem::program_for(const DrawItem& item, const Look& look) const {
        const auto pass = item.material->alpha_mode == resources::AlphaMode::Mask ? look.masked_pass : look.pass;
        if (const auto* shader = m_resources.get(item.material->shader); shader && shader->program(pass).is_valid())
            return shader->program(pass);
        return m_resources.get(m_resources.default_shader())->program(pass);
    }

    bool RenderSystem::same_batch(const u32 first, const u32 second, const Look& look) const {
        const auto& a = m_draws[first];
        const auto& b = m_draws[second];
        if (!look.levels.empty() && look.levels[first] != look.levels[second])
            return false;
        if (a.mesh != b.mesh || a.is_mirrored != b.is_mirrored || a.parameters || b.parameters)
            return false;
        if (a.material == b.material)
            return true;
        const auto is_plain = [](const DrawItem& item) {
            return item.material->alpha_mode == resources::AlphaMode::Opaque && !item.material->double_sided &&
                   item.material->inputs.values.empty() && item.material->inputs.images.empty();
        };
        return look.is_shadow && a.material->shader == b.material->shader && is_plain(a) && is_plain(b);
    }

    void RenderSystem::bind_material(graphics::DeviceContext& gpu, const DrawItem& item, const Look& look) {
        const auto white = m_resources.get(m_resources.white_texture())->handle;
        const auto bind = [&](const graphics::UniformId sampler, const u8 stage,
                              const Handle<resources::Texture> texture) {
            const auto* image = m_resources.get(texture);
            gpu.set_texture(sampler, stage, image && image->handle.is_valid() ? image->handle : white);
        };
        const auto& material = *item.material;
        const bool is_custom = material.shader != m_resources.default_shader();
        if (is_custom)
            bind_inputs(gpu, material.shader, material.inputs, m_resources);
        if (item.parameters)
            for (const auto& property : *item.parameters)
                upload_property(gpu, property);

        if (look.is_shadow && !is_custom && material.alpha_mode != resources::AlphaMode::Mask)
            return;
        bind(m_samplers.albedo, AlbedoStage, material.albedo_texture);
        bind(m_samplers.normal, NormalStage, material.normal_texture);
        bind(m_samplers.metal_rough, MetalRoughStage, material.metallic_roughness_texture);
        bind(m_samplers.emissive, EmissiveStage, material.emissive_texture);
        bind(m_samplers.occlusion, OcclusionStage, material.occlusion_texture);
    }

    void RenderSystem::bind_lighting(graphics::DeviceContext& gpu, const Viewport& viewport,
                                     const bool is_transparent) {
        using graphics::Sampling;
        resolve_samplers(gpu);
        const auto white = m_resources.get(m_resources.white_texture())->handle;
        const auto black = m_resources.get(m_resources.black_texture())->handle;
        const auto or_else = [](const Handle<graphics::Texture> texture, const Handle<graphics::Texture> stand_in) {
            return texture.is_valid() ? texture : stand_in;
        };
        const auto& images = viewport.resources();
        if (m_shadow.map.is_valid()) {
            gpu.set_texture(m_samplers.shadows, ShadowStage, m_shadow.map, Sampling::Compare);
            gpu.set_texture(m_samplers.shadow_depth, ShadowDepthStage, m_shadow.map, Sampling::Point);
        }
        gpu.set_texture(m_samplers.environment, EnvironmentStage, or_else(m_ibl.environment, black));
        gpu.set_texture(m_samplers.dfg, DfgStage, or_else(m_ibl.dfg, white));
        gpu.set_texture(m_samplers.ambient_occlusion, AmbientOcclusionStage,
                        or_else(images.texture(resource_names::AO), white));
        gpu.set_texture(
            m_samplers.reflections, ReflectionStage,
            or_else(images.texture(is_transparent ? resource_names::BEHIND : resource_names::REFLECTIONS), black));
        if (const auto fog = images.texture(resource_names::FOG); fog.is_valid())
            gpu.set_texture(m_samplers.fog, FogStage, fog);
        gpu.set_texture(m_samplers.lights, LightStage, viewport.light_grid().texture(), Sampling::Point);
        gpu.set_texture(m_samplers.probes, ProbeStage, m_indirect ? m_indirect->atlas() : black);
        bind_decals(gpu, viewport);
    }

    void RenderSystem::bind_decals(graphics::DeviceContext& gpu, const Viewport& viewport) {
        resolve_samplers(gpu);
        const auto decals = viewport.resources().texture(resource_names::DECALS);
        gpu.set_texture(m_samplers.decals, DecalStage, decals.is_valid() ? decals : m_no_decals,
                        graphics::Sampling::Point);
    }

    void RenderSystem::submit(graphics::DeviceContext& gpu, const u32 view_id, const std::span<const u32> items,
                              const Look& look, graphics::PipelineState state, const Viewport* viewport) {
        resolve_samplers(gpu);
        for (std::size_t begin = 0, end = 0; begin < items.size(); begin = end) {
            const auto& first = m_draws[items[begin]];
            m_instances.clear();
            for (end = begin; end < items.size(); ++end) {
                const auto& item = m_draws[items[end]];
                if (end > begin && !same_batch(items[begin], items[end], look))
                    break;
                m_instances.insert(m_instances.end(), item.rows.begin(), item.rows.end());
                m_instances.emplace_back(static_cast<f32>(item.object), look.flattens_near ? 1.0f : 0.0f,
                                         item.deformation, item.deformation_before);
            }

            const auto program = look.program.is_valid() ? look.program : program_for(first, look);
            if (!program.is_valid() || !gpu.has_room_for(program) ||
                !gpu.set_instances(m_instances, VECTORS_PER_INSTANCE))
                continue;

            const auto indices = look.is_wire ? m_resources.edges_of(first.mesh_handle) : first.mesh->index_buffer;
            if (!indices.is_valid())
                continue;
            state.cull = first.material->double_sided ? graphics::CullMode::None
                         : first.is_mirrored          ? graphics::CullMode::Front
                                                      : graphics::CullMode::Back;
            auto own = state;
            if (first.is_grass && state.depth_test == graphics::DepthTest::Equal)
                own.depth_test = graphics::DepthTest::LessEqual;
            if (first.is_water)
                own.depth_write = true;
            gpu.set_pipeline_state(own);
            gpu.set_vertex_buffer(0, first.mesh->vertex_buffer);
            if (first.mesh->skin_buffer.is_valid())
                gpu.set_vertex_buffer(1, first.mesh->skin_buffer);
            const u32 number = look.levels.empty() ? 0 : look.levels[items[begin]];
            const auto level = look.is_wire ? first.mesh->edge_levels[number] : first.mesh->level(number);
            gpu.set_index_range(indices, level.first, level.count);
            gpu.set_texture(m_samplers.objects, ObjectStage, m_draws.objects(), graphics::Sampling::Point);
            bind_material(gpu, first, look);
            if (viewport)
                bind_lighting(gpu, *viewport, look.is_transparent);
            gpu.submit(view_id, program);
        }
    }

    void RenderSystem::describe_view(graphics::DeviceContext& gpu, const u32 view_id, const Viewport& viewport) {
        m_view_uniforms.upload(gpu, view_id, values_of(viewport, false));
    }

    void RenderSystem::describe_output(graphics::DeviceContext& gpu, const u32 view_id, const Viewport& viewport) {
        const auto width = static_cast<f32>(viewport.width());
        const auto height = static_cast<f32>(viewport.height());
        auto values = values_of(viewport, false);
        values.screen = {width, height, 1.0f / width, 1.0f / height};
        m_view_uniforms.upload(gpu, view_id, values);
    }

    void RenderSystem::draw_geometry(graphics::DeviceContext& gpu, const u32 view_id, const Viewport& viewport) {
        describe_view(gpu, view_id, viewport);
        submit(gpu, view_id, m_opaque,
               {.pass = ShaderPass::Geometry, .masked_pass = ShaderPass::GeometryMasked, .levels = m_levels}, {},
               nullptr);
    }

    void RenderSystem::draw_wires(graphics::DeviceContext& gpu, const u32 view_id, const graphics::PipelineState& state,
                                  const Viewport& viewport) {
        const Look look{
            .pass = ShaderPass::Color, .masked_pass = ShaderPass::Color, .is_wire = true, .levels = m_levels};
        submit(gpu, view_id, m_opaque, look, state, &viewport);
        submit(gpu, view_id, m_transparent, look, state, &viewport);
    }

    void RenderSystem::draw_edges(graphics::DeviceContext& gpu, const u32 view_id, const Viewport& viewport) {
        auto values = values_of(viewport, false);
        values.view_mode = {static_cast<f32>(ViewMode::Wireframe), EDGES_TOWARDS_THE_EYE, 1.0f, 0.0f};
        m_view_uniforms.upload(gpu, view_id, values);
        draw_wires(gpu, view_id,
                   {.blend_mode = graphics::BlendMode::Premultiplied,
                    .primitive = graphics::PrimitiveType::Lines,
                    .depth_write = false},
                   viewport);
    }

    void RenderSystem::draw_opaque(graphics::DeviceContext& gpu, const u32 view_id, const Viewport& viewport) {
        if (viewport.mode() == ViewMode::Wireframe) {
            describe_view(gpu, view_id, viewport);
            draw_wires(gpu, view_id,
                       {.depth_test = graphics::DepthTest::Always,
                        .primitive = graphics::PrimitiveType::Lines,
                        .depth_write = false},
                       viewport);
            return;
        }
        describe_view(gpu, view_id, viewport);
        submit(gpu, view_id, m_opaque,
               {.pass = ShaderPass::Color, .masked_pass = ShaderPass::Color, .levels = m_levels},
               {.depth_test = graphics::DepthTest::Equal, .depth_write = false}, &viewport);
    }

    void RenderSystem::draw_transparent(graphics::DeviceContext& gpu, const u32 view_id, const Viewport& viewport) {
        if (m_transparent.empty() || viewport.mode() == ViewMode::Wireframe)
            return;
        gpu.keep_draw_order(view_id, true);
        m_view_uniforms.upload(gpu, view_id, values_of(viewport, true));
        submit(
            gpu, view_id, m_transparent,
            {.pass = ShaderPass::Color, .masked_pass = ShaderPass::Color, .is_transparent = true, .levels = m_levels},
            {.blend_mode = graphics::BlendMode::Premultiplied, .depth_write = false}, &viewport);
    }

    void RenderSystem::draw_casters(graphics::DeviceContext& gpu, const u32 view_id, const CasterView& view) {
        Frustum lit = Frustum::extract(view.view_proj, m_device.caps().homogeneous_depth);
        if (view.from_the_sun)
            lit.ignore_near_plane();
        m_draws.cull(lit, m_jobs, m_casters);
        std::erase_if(m_casters, [this, &view](const u32 i) {
            const auto& item = m_draws[i];
            const f32 away = view.from_the_sun ? 1.0f : item.bounds.center().distance_to(view.light);
            return !item.casts_shadow || is_see_through(*item.material) ||
                   (item.has_bounds && item.radius < view.texel * away);
        });

        Look look{.pass = ShaderPass::Shadow,
                  .masked_pass = ShaderPass::ShadowMasked,
                  .is_shadow = true,
                  .flattens_near = view.from_the_sun};
        const f32 error = view.texel * SHADOW_ERROR;
        m_caster_levels.assign(m_draws.size(), 0);
        choose_levels(m_casters,
                      {.eye = view.light,
                       .error = view.from_the_sun ? error : 0.0f,
                       .error_per_meter = view.from_the_sun ? 0.0f : error},
                      look, m_caster_levels);
        look.levels = m_caster_levels;

        gpu.set_view_transform(view_id, Matrix4::identity(), view.view_proj);
        m_view_uniforms.upload_frame(gpu, view_id, m_time, {static_cast<f32>(m_quality.shaders), 0.0f, 0.0f, 0.0f});
        submit(gpu, view_id, m_casters, look, {.color_write = false}, nullptr);
    }

    void RenderSystem::draw_ids(graphics::DeviceContext& gpu, const u32 view_id, const Matrix4& view_proj) {
        m_draws.cull(Frustum::extract(view_proj, m_device.caps().homogeneous_depth), m_jobs, m_casters);
        std::erase_if(m_casters, [this](const u32 i) { return m_draws[i].is_grass; });
        gpu.set_view_transform(view_id, Matrix4::identity(), view_proj);
        submit(gpu, view_id, m_casters,
               {.pass = ShaderPass::Shadow,
                .masked_pass = ShaderPass::Shadow,
                .is_shadow = true,
                .program = m_resources.program(resources::BuiltinShader::Picking)},
               {}, nullptr);
    }
} // namespace star::rendering
