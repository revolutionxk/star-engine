#include "star/rendering/systems/render_system.hpp"

#include "star/core/common.hpp"
#include "star/ecs/components/camera.hpp"
#include "star/ecs/components/transform.hpp"
#include "star/graphics/device.hpp"
#include "star/graphics/device_context.hpp"
#include "star/rendering/frustum.hpp"
#include "star/rendering/material_property.hpp"
#include "star/rendering/render_queue.hpp"
#include "star/rendering/render_scene.hpp"
#include "star/rendering/shader_uniforms.hpp"
#include "star/rendering/viewport.hpp"
#include "star/resources/material/material.hpp"
#include "star/resources/resource_manager.hpp"
#include "star/resources/shader/shader.hpp"

using namespace star;

namespace star::systems::detail {
    constexpr f32 MAX_SPOT_INNER_HALF_ANGLE_DEG = 89.0f;
    constexpr f32 MAX_SPOT_OUTER_HALF_ANGLE_DEG = 89.9f;
    constexpr f32 MIN_SPOT_ANGLE_GAP_DEG = 0.1f;

    [[nodiscard]] f32 spot_half_angle_cos(const f32 angle_deg) {
        return std::cos(radians(angle_deg));
    }

    enum MaterialOverride : u32 {
        OverrideNone = 0,
        OverrideBaseColor = 1u << 0,
        OverrideMaterialParams = 1u << 1,
        OverrideEmissive = 1u << 2,
    };

    [[nodiscard]] u32 collect_overrides(const std::vector<rendering::MaterialProperty>& params) {
        u32 mask = OverrideNone;
        for (const auto& p : params) {
            if (p.name == rendering::uniforms::BASE_COLOR)
                mask |= OverrideBaseColor;
            else if (p.name == rendering::uniforms::MATERIAL_PARAMS)
                mask |= OverrideMaterialParams;
            else if (p.name == rendering::uniforms::EMISSIVE_COLOR)
                mask |= OverrideEmissive;
        }
        return mask;
    }

    void upload_property(graphics::DeviceContext& ctx, const rendering::MaterialProperty& prop) {
        std::visit(
            [&]<typename Value>(const Value& v) {
                using T = std::decay_t<Value>;

                if constexpr (std::is_same_v<T, float>) {
                    const Vector4 padded{v, 0.0f, 0.0f, 0.0f};
                    ctx.set_uniform(ctx.uniform(prop.name, graphics::UniformType::Vec4), &padded);

                } else if constexpr (std::is_same_v<T, Vector2>) {
                    const Vector4 padded{v.x, v.y, 0.0f, 0.0f};
                    ctx.set_uniform(ctx.uniform(prop.name, graphics::UniformType::Vec4), &padded);

                } else if constexpr (std::is_same_v<T, Vector3>) {
                    const Vector4 padded{v.x, v.y, v.z, 0.0f};
                    ctx.set_uniform(ctx.uniform(prop.name, graphics::UniformType::Vec4), &padded);

                } else if constexpr (std::is_same_v<T, Vector4>) {
                    ctx.set_uniform(ctx.uniform(prop.name, graphics::UniformType::Vec4), &v);

                } else if constexpr (std::is_same_v<T, Matrix4>) {
                    ctx.set_uniform(ctx.uniform(prop.name, graphics::UniformType::Mat4), &v);

                } else if constexpr (std::is_same_v<T, graphics::ResourceHandle<graphics::Texture>>) {
                    if (v.is_valid())
                        ctx.set_texture(ctx.uniform(prop.name, graphics::UniformType::Sampler), prop.texture_stage, v);
                }
            },
            prop.value);
    }

    void submit_material(graphics::DeviceContext& ctx, const rendering::uniforms::SceneUniforms& ids,
                         const resources::Material& mat, const std::vector<rendering::MaterialProperty>& params,
                         resources::ResourceManager& rm, const bool transparent) {
        graphics::PipelineState state = mat.pipeline_state;
        if (transparent) {
            state.depth_write = false;
            if (state.blend_mode == graphics::BlendMode::Opaque) {
                state.blend_mode = graphics::BlendMode::AlphaBlend;
            }
        }
        ctx.set_pipeline_state(state);

        const u32 overridden = collect_overrides(params);

        if (!(overridden & OverrideBaseColor))
            ctx.set_uniform(ids.base_color, &mat.albedo_color);

        if (!(overridden & OverrideMaterialParams)) {
            const Vector4 pbr_params{mat.metallic, mat.roughness, 0.0f, 0.0f};
            ctx.set_uniform(ids.material_params, &pbr_params);
        }

        if (!(overridden & OverrideEmissive))
            ctx.set_uniform(ids.emissive_color, &mat.emissive_color);

        const auto bind_stage = [&](const graphics::UniformId sampler, const u8 stage,
                                    const graphics::ResourceHandle<resources::Texture>& handle) {
            if (handle.is_valid())
                if (const auto* tex = rm.get_texture(handle)) {
                    ctx.set_texture(sampler, stage, tex->handle);
                    return true;
                }
            if (const auto* white = rm.get_texture(rm.white_texture()))
                ctx.set_texture(sampler, stage, white->handle);
            return false;
        };

        const bool has_albedo =
            bind_stage(ids.sampler_albedo, rendering::uniforms::STAGE_ALBEDO, mat.albedo_texture);
        const bool has_normal =
            bind_stage(ids.sampler_normal, rendering::uniforms::STAGE_NORMAL, mat.normal_texture);
        const bool has_mr =
            bind_stage(ids.sampler_mr, rendering::uniforms::STAGE_MR, mat.metallic_roughness_texture);
        const bool has_emissive =
            bind_stage(ids.sampler_emissive, rendering::uniforms::STAGE_EMISSIVE, mat.emissive_texture);

        const Vector4 tex_flags{has_albedo ? 1.0f : 0.0f, has_normal ? 1.0f : 0.0f, has_mr ? 1.0f : 0.0f,
                                has_emissive ? 1.0f : 0.0f};
        ctx.set_uniform(ids.tex_flags, &tex_flags);

        for (const auto& prop : params)
            upload_property(ctx, prop);
    }

    [[nodiscard]] graphics::ResourceHandle<graphics::Shader> shader_for(const resources::Material* material,
                                                                        resources::ResourceManager& rm) {
        if (material && material->shader.is_valid()) {
            if (const auto* shader = rm.get_shader(material->shader); shader && shader->handle.is_valid())
                return shader->handle;
        }
        if (const auto* fallback = rm.get_shader(rm.default_shader()))
            return fallback->handle;
        return {};
    }
} // namespace star::systems::detail

namespace star::systems {
    RenderSystem::RenderSystem(graphics::Device& device, resources::ResourceManager& resource_manager)
        : m_device(device), m_resource_manager(resource_manager) {
        STAR_LOG_INFO(LogCategory::Rendering, "RenderSystem initialized");
    }

    RenderSystem::~RenderSystem() {
        STAR_LOG_INFO(LogCategory::Rendering, "RenderSystem shutdown");
    }

    void RenderSystem::set_environment(const graphics::ResourceHandle<resources::Texture> texture,
                                       const f32 intensity) {
        m_environment = {};
        if (const auto* map = m_resource_manager.get_texture(texture)) {
            m_environment = {
                .map = map->handle,
                .width = map->desc.width,
                .height = map->desc.height,
                .max_mip = static_cast<f32>(std::max(map->mipmap_count(), 1u) - 1),
                .intensity = intensity,
            };
        }
    }

    void RenderSystem::collect_lights(const rendering::RenderScene& scene) {
        m_light_env = {};
        auto& [pos_type, dir_range, color_int, cone, count] = m_light_env.lights;

        bool scene_has_directional = false;
        for (const auto& light : scene.lights) {
            if (light.type == rendering::LightSnapshot::Type::Directional) {
                scene_has_directional = true;
                break;
            }
        }

        const f32 sky_ambient_intensity = scene_has_directional ? 0.02f : 0.08f;
        const Vector3 ground_bounce =
            scene_has_directional ? Vector3{0.015f, 0.012f, 0.010f} : Vector3{0.035f, 0.030f, 0.025f};

        const auto push_light = [&](const Vector3& pos, const Vector3& dir, const Color4& color, const f32 intensity,
                                    const f32 type, const f32 range, const f32 inner_cos, const f32 outer_cos) {
            if (count >= rendering::uniforms::MAX_LIGHTS)
                return;
            const u32 i = count++;
            pos_type[i] = {pos.x, pos.y, pos.z, type};
            dir_range[i] = {dir.x, dir.y, dir.z, range};
            color_int[i] = {color.x, color.y, color.z, std::max(intensity, 0.0f)};
            cone[i] = {inner_cos, outer_cos, 0.0f, 0.0f};
        };

        bool directional_consumed = false;
        if (m_atmospheric.valid) {
            m_light_env.ambient_color = m_atmospheric.sky_color_rgb;
            m_light_env.ambient_intensity = sky_ambient_intensity;
            m_light_env.ground_color = ground_bounce;
            m_light_env.exposure = 0.85f;
            m_light_env.has_sky = true;
            m_light_env.has_sun = true;
            m_light_env.sun_direction = m_atmospheric.sun_direction;
            m_light_env.sun_luminance_rgb = m_atmospheric.sun_color_rgb * m_atmospheric.sun_intensity;
            m_light_env.sky_luminance_rgb = m_atmospheric.sky_color_rgb;

            if (!scene_has_directional) {
                push_light({0, 0, 0}, m_atmospheric.directional_dir,
                           Color4{m_atmospheric.sun_color_rgb.x, m_atmospheric.sun_color_rgb.y,
                                  m_atmospheric.sun_color_rgb.z, 1.0f},
                           m_atmospheric.sun_intensity, 0.0f, 0.0f, 0.0f, 0.0f);
                directional_consumed = true;
            }
        } else {
            m_light_env.ambient_color = {0.45f, 0.55f, 0.7f};
            m_light_env.ambient_intensity = 0.08f;
            m_light_env.ground_color = {0.035f, 0.03f, 0.025f};
            m_light_env.exposure = 0.85f;
            m_light_env.sky_luminance_rgb = m_light_env.ambient_color;
            m_light_env.sun_luminance_rgb = {0.0f, 0.0f, 0.0f};
        }

        for (const auto& light : scene.lights) {
            const Color4 light_color = light.color;
            f32 type_id = 0.0f;
            f32 inner_cone_cos = 0.0f;
            f32 outer_cone_cos = 0.0f;
            switch (light.type) {
                case rendering::LightSnapshot::Type::Directional:
                    if (directional_consumed)
                        continue;
                    type_id = 0.0f;
                    directional_consumed = true;
                    m_light_env.has_sun = true;
                    m_light_env.sun_direction = -light.direction;
                    m_light_env.sun_luminance_rgb = {light_color.x * light.intensity, light_color.y * light.intensity,
                                                     light_color.z * light.intensity};

                    if (!m_light_env.has_sky) {
                        m_light_env.ambient_color = {light_color.x, light_color.y, light_color.z};
                        m_light_env.ambient_intensity = std::max(light.ambient_intensity, 0.0f);
                        m_light_env.sky_luminance_rgb = m_light_env.ambient_color;
                    }
                    break;
                case rendering::LightSnapshot::Type::Point:
                    type_id = 1.0f;
                    break;
                case rendering::LightSnapshot::Type::Spot:
                    type_id = 2.0f;
                    {
                        const f32 inner_angle =
                            std::clamp(light.inner_cone_angle_deg, 0.0f, detail::MAX_SPOT_INNER_HALF_ANGLE_DEG);
                        const f32 outer_angle =
                            std::clamp(std::max(light.outer_cone_angle_deg, inner_angle + detail::MIN_SPOT_ANGLE_GAP_DEG),
                                       inner_angle + detail::MIN_SPOT_ANGLE_GAP_DEG, detail::MAX_SPOT_OUTER_HALF_ANGLE_DEG);
                        inner_cone_cos = detail::spot_half_angle_cos(inner_angle);
                        outer_cone_cos = detail::spot_half_angle_cos(outer_angle);
                    }
                    break;
            }

            push_light(light.position, light.direction, light_color, light.intensity, type_id, light.range,
                       inner_cone_cos, outer_cone_cos);
        }
    }

    void RenderSystem::submit_lighting(graphics::DeviceContext& context, const bool receive_shadow) const {
        const auto& packed = m_light_env.lights;
        const auto& ids = m_uniforms;
        constexpr u16 max = rendering::uniforms::MAX_LIGHTS;

        context.set_uniform(ids.lights_pos_type, packed.pos_type.data(), max);
        context.set_uniform(ids.lights_dir_range, packed.dir_range.data(), max);
        context.set_uniform(ids.lights_color_int, packed.color_int.data(), max);
        context.set_uniform(ids.lights_cone, packed.cone.data(), max);

        const Vector4 count{static_cast<f32>(packed.count), 0.0f, 0.0f, 0.0f};
        context.set_uniform(ids.lights_count, &count);

        const Vector4 ambient_color{m_light_env.ambient_color.x, m_light_env.ambient_color.y,
                                    m_light_env.ambient_color.z, m_light_env.ambient_intensity};
        context.set_uniform(ids.ambient_color, &ambient_color);

        const Vector4 ground_color{m_light_env.ground_color.x, m_light_env.ground_color.y, m_light_env.ground_color.z,
                                   m_light_env.exposure};
        context.set_uniform(ids.ground_color, &ground_color);

        const Vector4 env_sky_color{m_light_env.sky_luminance_rgb.x, m_light_env.sky_luminance_rgb.y,
                                    m_light_env.sky_luminance_rgb.z, m_light_env.has_sky ? 1.0f : 0.0f};
        context.set_uniform(ids.env_sky_color, &env_sky_color);

        const Vector4 env_sun_dir{m_light_env.sun_direction.x, m_light_env.sun_direction.y, m_light_env.sun_direction.z,
                                  m_light_env.has_sun ? 1.0f : 0.0f};
        context.set_uniform(ids.env_sun_dir, &env_sun_dir);

        const Vector4 env_sun_color{m_light_env.sun_luminance_rgb.x, m_light_env.sun_luminance_rgb.y,
                                    m_light_env.sun_luminance_rgb.z, 0.0f};
        context.set_uniform(ids.env_sun_color, &env_sun_color);

        const bool shadowed = m_shadow.enabled && receive_shadow;
        const Vector4 shadow_params{shadowed ? static_cast<f32>(m_shadow.cascade_count) : 0.0f, m_shadow.bias,
                                    m_shadow.texel_size, m_shadow.origin_bottom_left ? 1.0f : 0.0f};
        context.set_uniform(ids.shadow_params, &shadow_params);

        const Vector4 shadow_params2{m_shadow.atlas_scale, m_shadow.normal_bias,
                                     m_shadow.visualize ? 1.0f : 0.0f, 0.0f};
        context.set_uniform(ids.shadow_params2, &shadow_params2);

        std::array<Matrix4, rendering::MAX_SHADOW_CASCADES> cascade_vp{};
        std::array<Vector4, rendering::MAX_SHADOW_CASCADES> cascade_offsets{};
        Vector4 cascade_splits{};
        for (u32 i = 0; i < rendering::MAX_SHADOW_CASCADES; ++i) {
            cascade_vp[i] = m_shadow.cascades[i].view_proj;
            cascade_offsets[i] = {m_shadow.cascades[i].atlas_offset.x, m_shadow.cascades[i].atlas_offset.y,
                                  m_shadow.cascades[i].texel_world_size,
                                  1.0f / std::max(m_shadow.cascades[i].depth_range, 1e-3f)};
            (&cascade_splits.x)[i] = m_shadow.cascades[i].split_far;
        }
        context.set_uniform(ids.cascade_view_proj, cascade_vp.data(), rendering::MAX_SHADOW_CASCADES);
        context.set_uniform(ids.cascade_offsets, cascade_offsets.data(), rendering::MAX_SHADOW_CASCADES);
        context.set_uniform(ids.cascade_splits, &cascade_splits);
        if (m_shadow.map.is_valid())
            context.set_texture(ids.sampler_shadow, rendering::uniforms::STAGE_SHADOW, m_shadow.map);

        const bool ibl_enabled = m_environment.map.is_valid() && m_ibl.is_valid();
        const Vector4 ibl_params{ibl_enabled ? 1.0f : 0.0f, m_environment.max_mip, m_environment.intensity, 0.0f};
        context.set_uniform(ids.ibl_params, &ibl_params);

        const Vector4 ibl_params2{m_ibl.specular_levels, m_ibl.specular_strip_pad, 0.0f, 0.0f};
        context.set_uniform(ids.ibl_params2, &ibl_params2);

        const auto* black = m_resource_manager.get_texture(m_resource_manager.black_texture());
        const auto fallback = black ? black->handle : graphics::ResourceHandle<graphics::Texture>{};

        context.set_texture(ids.sampler_specular_env, rendering::uniforms::STAGE_SPECULAR_ENV,
                            ibl_enabled ? m_ibl.specular : fallback);
        context.set_texture(ids.sampler_irradiance_env, rendering::uniforms::STAGE_IRRADIANCE_ENV,
                            ibl_enabled ? m_ibl.irradiance : fallback);
        context.set_texture(ids.sampler_brdf_lut, rendering::uniforms::STAGE_BRDF_LUT,
                            ibl_enabled ? m_ibl.brdf_lut : fallback);
    }

    void RenderSystem::render(const rendering::RenderScene& scene, graphics::DeviceContext& context, const u32 view_id,
                              rendering::Viewport* viewport) {
        if (!scene.active) {
            return;
        }

        m_render_queue.clear();

        if (!m_uniforms.is_resolved()) {
            m_uniforms.resolve(context);
        }

        collect_lights(scene);

        if (!viewport || !viewport->has_camera()) {
            STAR_LOG_WARN(LogCategory::Rendering, "No active camera found in scene '{}'", scene.name);
            return;
        }

        viewport->motion().advance();

        collect_renderables(scene, viewport);

        m_render_queue.sort();

        execute_render_queue(context, view_id, *viewport);
    }

    void RenderSystem::collect_renderables(const rendering::RenderScene& scene, const rendering::Viewport* viewport) {
        if (!viewport) {
            return;
        }

        const auto& camera_position = viewport->camera_position();
        const rendering::Frustum frustum =
            rendering::Frustum::extract(viewport->projection_matrix() * viewport->view_matrix());

        const auto count = static_cast<u32>(scene.renderables.size());
        if (count == 0) {
            return;
        }

        m_visible.assign(count, 0);

        const auto cull = [&](const u32 begin, const u32 end) {
            for (u32 i = begin; i < end; ++i) {
                const auto& item = scene.renderables[i];
                if (!item.mesh.is_valid())
                    continue;
                if (item.has_bounds && !frustum.intersects_aabb_world(item.bounds, item.model_matrix))
                    continue;
                m_visible[i] = 1;
            }
        };

        if (m_jobs && count >= PARALLEL_CULL_THRESHOLD) {
            m_jobs->parallel_for(count, CULL_GRAIN, cull);
        } else {
            cull(0, count);
        }

        for (u32 i = 0; i < count; ++i) {
            if (m_visible[i] == 0) {
                continue;
            }

            const auto& item = scene.renderables[i];

            rendering::DrawCall draw_call;
            draw_call.model_matrix = item.model_matrix;
            draw_call.mesh = item.mesh;
            draw_call.material = item.material;
            draw_call.layer = item.layer;
            draw_call.parameters = item.parameters;
            draw_call.entity_id = item.entity_id;
            draw_call.receive_shadow = item.receive_shadow;
            draw_call.distance_sq = camera_position.distance_squared_to(item.world_position);

            draw_call.is_transparent = item.is_transparent;
            if (!draw_call.is_transparent && item.material.is_valid()) {
                if (const auto* material = m_resource_manager.get_material(item.material)) {
                    draw_call.is_transparent = material->pipeline_state.blend_mode != graphics::BlendMode::Opaque;
                }
            }

            m_render_queue.submit(draw_call);
        }
    }

    void RenderSystem::execute_render_queue(graphics::DeviceContext& context, const u32 view_id,
                                            rendering::Viewport& viewport) const {
        viewport.bind(context, view_id);
        const Vector3& cp = viewport.camera_position();
        const Vector4 cam_pos{cp.x, cp.y, cp.z, 0.0f};

        submit_draw_calls(context, view_id, viewport, cam_pos, m_render_queue.opaque_commands(), false);
        submit_draw_calls(context, view_id, viewport, cam_pos, m_render_queue.transparent_commands(), true);
    }

    void RenderSystem::submit_draw_calls(graphics::DeviceContext& context, const u32 view_id,
                                         rendering::Viewport& viewport, const Vector4& cam_pos,
                                         const std::vector<rendering::DrawCall>& commands,
                                         const bool transparent) const {
        for (const auto& command : commands) {
            if (!command.mesh.is_valid()) {
                continue;
            }

            const auto* mesh = m_resource_manager.get_mesh(command.mesh);
            if (!mesh) {
                STAR_LOG_WARN(LogCategory::Rendering, "Failed to get mesh from handle");
                continue;
            }

            if (!mesh->vertex_buffer.is_valid() || !mesh->index_buffer.is_valid()) {
                STAR_LOG_WARN(LogCategory::Rendering, "Mesh has invalid buffers");
                continue;
            }

            const auto* material =
                command.material.is_valid() ? m_resource_manager.get_material(command.material) : nullptr;
            const auto shader = detail::shader_for(material, m_resource_manager);
            if (!shader.is_valid()) {
                STAR_LOG_WARN(LogCategory::Rendering, "No valid shader available for rendering");
                continue;
            }
            if (!context.has_room_for(shader)) {
                continue;
            }

            context.set_transform(command.model_matrix);
            context.set_vertex_buffer(0, mesh->vertex_buffer);
            context.set_index_buffer(mesh->index_buffer);

            if (material) {
                detail::submit_material(context, m_uniforms, *material, command.parameters, m_resource_manager,
                                        transparent);
            }
            submit_lighting(context, command.receive_shadow);

            context.set_uniform(m_uniforms.prev_model,
                                &viewport.motion().track(command.entity_id, command.model_matrix));
            context.set_uniform(m_uniforms.cam_pos, &cam_pos);
            context.set_uniform(m_uniforms.cur_view_proj_nj, &viewport.cur_view_proj());
            context.set_uniform(m_uniforms.prev_view_proj, &viewport.prev_view_proj());
            context.submit(view_id, shader);
        }
    }
} // namespace star::systems
