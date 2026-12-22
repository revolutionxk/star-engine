#include "star/scene/scene_render_extractor.hpp"

#include <unordered_map>

#include "star/core/common.hpp"
#include "star/ecs/components/camera.hpp"
#include "star/ecs/components/transform.hpp"
#include "star/ecs/components/transform_interpolation.hpp"
#include "star/rendering/components/atmosphere.hpp"
#include "star/rendering/components/light.hpp"
#include "star/rendering/components/material_instance.hpp"
#include "star/rendering/components/mesh_renderer.hpp"
#include "star/rendering/render_scene.hpp"
#include "star/rendering/sky/sun.hpp"
#include "star/resources/resource_manager.hpp"
#include "star/scene/scene.hpp"

namespace star::scene {
    namespace detail {
        rendering::LightSnapshot::Type to_snapshot(const components::Light::Type t) noexcept {
            switch (t) {
                case components::Light::Type::Point:
                    return rendering::LightSnapshot::Type::Point;
                case components::Light::Type::Spot:
                    return rendering::LightSnapshot::Type::Spot;
                case components::Light::Type::Directional:
                default:
                    return rendering::LightSnapshot::Type::Directional;
            }
        }

        struct WorldPose {
            Matrix4 matrix{};
            Quaternion rotation{0.0f, 0.0f, 0.0f, 1.0f};

            [[nodiscard]] Vector3 position() const {
                return {matrix[3].x, matrix[3].y, matrix[3].z};
            }
        };

        using PoseCache = std::unordered_map<u64, WorldPose>;
    } // namespace detail

    struct SceneRenderExtractor::QueryCache {
        flecs::world* world{nullptr};
        flecs::query<const components::Camera, const components::Transform, const components::PrimaryCamera> cameras;
        flecs::query<const components::Light> lights;
        flecs::query<const components::Atmosphere> atmospheres;
        flecs::query<const components::MeshRenderer, const components::Transform> renderables;

        void rebuild_for(flecs::world& w) {
            world = &w;
            cameras = w.query<const components::Camera, const components::Transform, const components::PrimaryCamera>();
            lights = w.query<const components::Light>();
            atmospheres = w.query<const components::Atmosphere>();
            renderables = w.query<const components::MeshRenderer, const components::Transform>();
        }

        static detail::WorldPose local_pose(const flecs::entity e, const f32 alpha) {
            const auto* xf = e.try_get<components::Transform>();
            if (!xf)
                return {};

            const auto* interp = alpha < 1.0f ? e.try_get<components::TransformInterpolation>() : nullptr;
            if (!interp)
                return {xf->to_matrix(), xf->rotation};

            const Vector3 position = interp->previous_position.lerp(xf->position, alpha);
            const Quaternion rotation = interp->previous_rotation.slerp(xf->rotation, alpha);
            const Vector3 scale = interp->previous_scale.lerp(xf->scale, alpha);
            return {Matrix4::translate(position) * Matrix4::from_quaternion(rotation) * Matrix4::scale(scale),
                    rotation};
        }

        static detail::WorldPose world_pose(const flecs::entity e, const f32 alpha, detail::PoseCache& cache) {
            if (const auto it = cache.find(e.id()); it != cache.end())
                return it->second;

            detail::WorldPose pose = local_pose(e, alpha);
            if (const flecs::entity parent = e.parent(); parent.is_valid()) {
                const detail::WorldPose inherited = world_pose(parent, alpha, cache);
                pose = {inherited.matrix * pose.matrix, inherited.rotation * pose.rotation};
            }

            cache.emplace(e.id(), pose);
            return pose;
        }
    };

    SceneRenderExtractor::SceneRenderExtractor() : m_cache(std::make_unique<QueryCache>()) {}

    SceneRenderExtractor::~SceneRenderExtractor() = default;

    void SceneRenderExtractor::reset() {
        m_cache = std::make_unique<QueryCache>();
    }

    SceneRenderExtractor::SceneRenderExtractor(SceneRenderExtractor&&) noexcept = default;
    SceneRenderExtractor& SceneRenderExtractor::operator=(SceneRenderExtractor&&) noexcept = default;

    void SceneRenderExtractor::extract(Scene& scene, rendering::RenderScene& out, const f32 alpha) const {
        out.clear();
        out.name = scene.name();
        out.settings = scene.render_settings();
        out.active = scene.is_active();
        if (!out.active) {
            return;
        }

        auto& world = scene.world().native();
        if (m_cache->world != &world) {
            m_cache->rebuild_for(world);
        }

        detail::PoseCache poses;
        m_cache->cameras.each([&](const flecs::entity e, const components::Camera& cam, const components::Transform& xf,
                                  const components::PrimaryCamera&) {
            if (out.primary_camera.has_value()) {
                return;
            }
            rendering::CameraSnapshot snap;
            snap.fov_y = cam.fov_y;
            snap.near_plane = cam.near_plane;
            snap.far_plane = cam.far_plane;
            snap.aspect_ratio = cam.aspect_ratio;
            const detail::WorldPose pose = QueryCache::world_pose(e, alpha, poses);
            snap.position = pose.position();
            snap.rotation = pose.rotation;
            snap.scale = xf.scale;
            out.primary_camera = snap;
        });

        m_cache->lights.each([&](const flecs::entity e, const components::Light& light) {
            rendering::LightSnapshot snap;
            snap.type = detail::to_snapshot(light.type);
            snap.position = QueryCache::world_pose(e, alpha, poses).position();
            const f32 dir_len_sq = light.direction.x * light.direction.x + light.direction.y * light.direction.y +
                                   light.direction.z * light.direction.z;
            snap.direction = dir_len_sq > 1e-6f ? light.direction.normalized() : Vector3{0.0f, -1.0f, 0.0f};
            if (const flecs::entity parent = e.parent(); parent.is_valid())
                snap.direction = QueryCache::world_pose(parent, alpha, poses).rotation * snap.direction;
            snap.color = light.color;
            snap.intensity = light.intensity;
            snap.ambient_intensity = light.ambient_intensity;
            snap.range = light.range;
            snap.inner_cone_angle_deg = light.inner_cone_angle_deg;
            snap.outer_cone_angle_deg = light.outer_cone_angle_deg;
            snap.cast_shadows = light.cast_shadows;
            out.lights.push_back(snap);
        });

        const auto* environment = m_resources ? m_resources->get(out.settings.environment) : nullptr;
        const bool has_environment = environment && environment->handle.is_valid();
        m_cache->atmospheres.each([&](flecs::entity, const components::Atmosphere& sky) {
            if (out.atmosphere.has_value() || !sky.enabled || has_environment)
                return;
            out.atmosphere = rendering::AtmosphereSnapshot{
                .turbidity = sky.turbidity,
                .ground_color = sky.ground_color,
                .sun_size = sky.sun_size,
                .stars = sky.stars,
            };
        });
        rendering::light_from_sky(out);

        out.renderables.reserve(64);
        m_cache->renderables.each(
            [&](const flecs::entity e, const components::MeshRenderer& mr, const components::Transform&) {
                if (!mr.visible || !mr.mesh.is_valid()) {
                    return;
                }
                const detail::WorldPose pose = QueryCache::world_pose(e, alpha, poses);

                rendering::RenderableSnapshot snap;
                snap.model_matrix = pose.matrix;
                snap.world_position = pose.position();
                snap.entity_id = e.id();
                snap.mesh = mr.mesh;
                snap.material = mr.material;
                snap.layer = mr.layer;
                snap.cast_shadow = mr.cast_shadow;
                snap.receive_shadow = mr.receive_shadow;
                if (m_resources) {
                    if (const auto* mesh = m_resources->get(mr.mesh)) {
                        snap.bounds = mesh->bounds;
                        snap.has_bounds = true;
                    }
                }
                if (const auto* mi = e.try_get<components::MaterialInstance>()) {
                    snap.parameters = mi->parameters;
                    if (mi->material.is_valid()) {
                        snap.material = mi->material;
                    }
                }
                out.renderables.push_back(std::move(snap));
            });
    }
} // namespace star::scene
