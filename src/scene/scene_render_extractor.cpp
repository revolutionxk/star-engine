#include "star/scene/scene_render_extractor.hpp"

#include <unordered_map>

#include "star/animation/pose.hpp"
#include "star/core/common.hpp"
#include "star/ecs/components/camera.hpp"
#include "star/ecs/components/transform.hpp"
#include "star/physics/components/character_controller.hpp"
#include "star/physics/components/collider.hpp"
#include "star/physics/components/ragdoll.hpp"
#include "star/physics/components/rigid_body.hpp"
#include "star/physics/components/water.hpp"
#include "star/rendering/components/atmosphere.hpp"
#include "star/rendering/components/clouds.hpp"
#include "star/rendering/components/decal.hpp"
#include "star/rendering/components/fog.hpp"
#include "star/rendering/components/image_zone.hpp"
#include "star/rendering/components/indirect_light_volume.hpp"
#include "star/rendering/components/light.hpp"
#include "star/rendering/components/material_instance.hpp"
#include "star/rendering/components/mesh_renderer.hpp"
#include "star/rendering/components/particles.hpp"
#include "star/rendering/components/reflection_probe.hpp"
#include "star/rendering/render_scene.hpp"
#include "star/rendering/sky/sun.hpp"
#include "star/resources/resource_manager.hpp"
#include "star/scene/components/grass.hpp"
#include "star/scene/components/scatter.hpp"
#include "star/scene/components/terrain.hpp"
#include "star/scene/grass_fields.hpp"
#include "star/scene/morphing.hpp"
#include "star/scene/scattering.hpp"
#include "star/scene/scene.hpp"
#include "star/scene/skinning.hpp"
#include "star/scene/terrain_meshes.hpp"
#include "star/scene/water_surfaces.hpp"

namespace star::scene {
    constexpr f32 FALLEN_BODY = 0.55f;

    static rendering::LightSnapshot::Type to_snapshot(const components::Light::Type t) noexcept {
        switch (t) {
            case components::Light::Type::Point:
                return rendering::LightSnapshot::Type::Point;
            case components::Light::Type::Spot:
                return rendering::LightSnapshot::Type::Spot;
            case components::Light::Type::Area:
                return rendering::LightSnapshot::Type::Area;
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

    struct SceneRenderExtractor::QueryCache {
        flecs::world* world{nullptr};
        flecs::query<const components::Camera, const components::Transform, const components::PrimaryCamera> cameras;
        flecs::query<const components::Light> lights;
        flecs::query<const components::Atmosphere> atmospheres;
        flecs::query<const components::Fog> fogs;
        flecs::query<const components::Clouds> clouds;
        flecs::query<const components::IndirectLightVolume> light_volumes;
        flecs::query<const components::ReflectionProbe> reflection_probes;
        flecs::query<const components::Particles> particles;
        flecs::query<const components::Decal> decals;
        flecs::query<const components::ImageZone> image_zones;
        flecs::query<const components::MeshRenderer, const components::Transform> renderables;
        flecs::query<const components::Terrain> terrains;
        flecs::query<const components::Scatter> scatters;
        flecs::query<const components::CharacterController> characters;
        flecs::query<const components::RigidBody, const components::Collider> bodies;
        flecs::query<const components::Ragdoll> ragdolls;
        TerrainMeshes terrain_meshes;
        GrassFields grass_fields;
        WaterSurfaces water_surfaces;
        flecs::query<const components::Water> waters;
        Skinning skinning;

        void rebuild_for(flecs::world& w) {
            world = &w;
            cameras = w.query<const components::Camera, const components::Transform, const components::PrimaryCamera>();
            lights = w.query<const components::Light>();
            atmospheres = w.query<const components::Atmosphere>();
            fogs = w.query<const components::Fog>();
            clouds = w.query<const components::Clouds>();
            light_volumes = w.query<const components::IndirectLightVolume>();
            reflection_probes = w.query<const components::ReflectionProbe>();
            particles = w.query<const components::Particles>();
            decals = w.query<const components::Decal>();
            image_zones = w.query<const components::ImageZone>();
            renderables = w.query<const components::MeshRenderer, const components::Transform>();
            terrains = w.query<const components::Terrain>();
            scatters = w.query<const components::Scatter>();
            waters = w.query<const components::Water>();
            characters = w.query<const components::CharacterController>();
            bodies = w.query<const components::RigidBody, const components::Collider>();
            ragdolls = w.query<const components::Ragdoll>();
        }

        void add_grass_pushers(PoseCache& poses, std::vector<rendering::GrassPusher>& out) const;

        static WorldPose world_pose(const flecs::entity e, PoseCache& cache) {
            if (const auto it = cache.find(e.id()); it != cache.end())
                return it->second;

            const auto* transform = e.try_get<components::Transform>();
            WorldPose pose = transform ? WorldPose{transform->to_matrix(), transform->rotation} : WorldPose{};
            if (const flecs::entity parent = e.parent(); parent.is_valid()) {
                const WorldPose inherited = world_pose(parent, cache);
                pose = {inherited.matrix * pose.matrix, inherited.rotation * pose.rotation};
            }

            cache.emplace(e.id(), pose);
            return pose;
        }
    };

    static Vector3 half_size_of(const components::Collider& collider) {
        switch (collider.shape) {
            case physics::ColliderShape::Sphere:
                return {collider.radius, collider.radius, collider.radius};
            case physics::ColliderShape::Capsule:
                return {collider.radius, collider.half_height + collider.radius, collider.radius};
            default:
                return collider.half_extents;
        }
    }

    void SceneRenderExtractor::QueryCache::add_grass_pushers(PoseCache& poses,
                                                             std::vector<rendering::GrassPusher>& out) const {
        characters.each([&](const flecs::entity e, const components::CharacterController& character) {
            out.push_back({world_pose(e, poses).position(), character.radius * 1.5f});
        });
        bodies.each(
            [&](const flecs::entity e, const components::RigidBody& body, const components::Collider& collider) {
                if (body.motion == physics::MotionType::Static || collider.is_trigger)
                    return;
                const Vector3 half = half_size_of(collider);
                const auto box =
                    AABB{collider.center - half, collider.center + half}.transformed(world_pose(e, poses).matrix);
                const Vector3 reach = box.half_extents();
                out.push_back({box.center() - Vector3{0.0f, reach.y, 0.0f}, std::max(reach.x, reach.z)});
            });
        ragdolls.each([&](const flecs::entity, const components::Ragdoll& ragdoll) {
            if (ragdoll.has_fallen || ragdoll.state == physics::RagdollState::Limp)
                out.push_back({ragdoll.position - Vector3{0.0f, 0.2f, 0.0f}, FALLEN_BODY});
        });
    }

    SceneRenderExtractor::SceneRenderExtractor() : m_cache(std::make_unique<QueryCache>()) {}

    SceneRenderExtractor::~SceneRenderExtractor() = default;

    void SceneRenderExtractor::reset() {
        m_cache = std::make_unique<QueryCache>();
    }

    SceneRenderExtractor::SceneRenderExtractor(SceneRenderExtractor&&) noexcept = default;
    SceneRenderExtractor& SceneRenderExtractor::operator=(SceneRenderExtractor&&) noexcept = default;

    void SceneRenderExtractor::extract(Scene& scene, rendering::RenderScene& out) const {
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

        PoseCache poses;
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
            snap.has_depth_of_field = cam.has_depth_of_field;
            snap.focus_distance = cam.focus_distance;
            snap.aperture = cam.aperture;
            snap.motion_blur = cam.motion_blur;
            const WorldPose pose = QueryCache::world_pose(e, poses);
            snap.position = pose.position();
            snap.rotation = pose.rotation;
            snap.scale = xf.scale;
            out.primary_camera = snap;
        });

        m_cache->lights.each([&](const flecs::entity e, const components::Light& light) {
            rendering::LightSnapshot snap;
            snap.type = to_snapshot(light.type);
            const auto pose = QueryCache::world_pose(e, poses);
            snap.position = pose.position();
            snap.direction = pose.rotation * Vector3::forward();
            snap.color = light.color;
            snap.intensity = light.intensity;
            snap.ambient_intensity = light.ambient_intensity;
            snap.range = light.range;
            snap.inner_cone_angle_deg = light.inner_cone_angle_deg;
            snap.outer_cone_angle_deg = light.outer_cone_angle_deg;
            snap.right = pose.rotation * Vector3::right();
            snap.width = std::max(light.width, 0.01f);
            snap.height = std::max(light.height, 0.01f);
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

        m_cache->light_volumes.each([&](const flecs::entity e, const components::IndirectLightVolume& volume) {
            if (volume.enabled)
                out.light_volumes.push_back({
                    .center = QueryCache::world_pose(e, poses).position() + Vector3{0.0f, volume.size.y * 0.5f, 0.0f},
                    .size = volume.size,
                    .spacing = volume.spacing,
                    .brightness = volume.brightness,
                });
        });

        m_cache->reflection_probes.each([&](const flecs::entity e, const components::ReflectionProbe& probe) {
            if (!probe.enabled)
                return;
            const Vector3 floor = QueryCache::world_pose(e, poses).position();
            const Vector3 half{probe.size.x * 0.5f, 0.0f, probe.size.z * 0.5f};
            out.reflection_probes.push_back({
                .eye = floor + Vector3{0.0f, probe.height, 0.0f},
                .low = floor - half,
                .high = floor + half + Vector3{0.0f, probe.size.y, 0.0f},
                .fade = probe.fade,
                .brightness = probe.brightness,
            });
        });

        m_cache->fogs.each([&](const flecs::entity e, const components::Fog& fog) {
            if (out.fog.has_value() || !fog.enabled || fog.density <= 0.0f)
                return;
            out.fog = rendering::FogSnapshot{
                .density = fog.density,
                .color = fog.color,
                .scattering = fog.scattering,
                .base_height = fog.base_height + QueryCache::world_pose(e, poses).position().y,
                .thinning = fog.thinning,
                .ambient = fog.ambient,
                .distance = fog.distance,
            };
        });

        m_cache->clouds.each([&](const flecs::entity, const components::Clouds& clouds) {
            if (clouds.enabled && !out.clouds)
                out.clouds = clouds;
        });

        m_cache->particles.each([&](const flecs::entity e, const components::Particles& particles) {
            const auto* texture = m_resources ? m_resources->get(particles.texture) : nullptr;
            out.particles.push_back({.entity_id = e.id(),
                                     .place = QueryCache::world_pose(e, poses).matrix,
                                     .texture = texture ? texture->handle : Handle<graphics::Texture>{},
                                     .look = particles});
        });

        m_cache->image_zones.each([&](const flecs::entity e, const components::ImageZone& zone) {
            out.image_zones.push_back(
                {.center = QueryCache::world_pose(e, poses).position() + Vector3{0.0f, zone.size.y * 0.5f, 0.0f},
                 .look = zone});
        });

        m_cache->decals.each([&](const flecs::entity e, const components::Decal& decal) {
            if (!decal.enabled || decal.visibility() <= 0.0f)
                return;
            const auto [position, rotation, scale] = QueryCache::world_pose(e, poses).matrix.decompose();
            out.decals.push_back(
                {.position = position, .rotation = rotation, .material = decal.material, .look = decal});
        });

        if (m_resources) {
            m_cache->terrain_meshes.begin();
            m_cache->grass_fields.begin();
            m_cache->terrains.each([&](const flecs::entity e, const components::Terrain& terrain) {
                const auto place = QueryCache::world_pose(e, poses).position();
                const auto* grass = e.try_get<components::Grass>();
                if (grass && !grass->enabled)
                    grass = nullptr;
                m_cache->terrain_meshes.add(ecs::Entity{e}, terrain, grass, place, *m_resources, out.renderables);
                if (grass)
                    m_cache->grass_fields.add(ecs::Entity{e}, *grass, terrain, place, *m_resources, out.grass);
            });
            m_cache->terrain_meshes.end(*m_resources);
            m_cache->grass_fields.end(*m_resources);
            if (!out.grass.empty())
                m_cache->add_grass_pushers(poses, out.grass_pushers);
            m_cache->scatters.each([&](const flecs::entity e, const components::Scatter& scatter) {
                const auto things = scene.scattering().things_of(ecs::Entity{e}, *m_resources, scene.prefabs());
                if (!things)
                    return;
                for (const auto& part : things->parts)
                    out.scattered.push_back({.entity_id = e.id(),
                                             .origin = QueryCache::world_pose(e, poses).position(),
                                             .places = {things, &things->places},
                                             .mesh = part.mesh,
                                             .material = part.material,
                                             .part = part.place,
                                             .reach = scatter.reach,
                                             .cast_shadow = part.cast_shadow,
                                             .receive_shadow = part.receive_shadow});
            });
            scene.scattering().forget_dead(scene.world());
            m_cache->water_surfaces.begin();
            m_cache->waters.each([&](const flecs::entity e, const components::Water& water) {
                if (water.enabled)
                    m_cache->water_surfaces.add(ecs::Entity{e}, water, QueryCache::world_pose(e, poses).position(),
                                                *m_resources, out.waters);
            });
            m_cache->water_surfaces.end(*m_resources);
        }

        m_cache->renderables.each([&](const flecs::entity e, const components::MeshRenderer& mr,
                                      const components::Transform&) {
            if (!mr.visible || !mr.mesh.is_valid()) {
                return;
            }
            const WorldPose pose = QueryCache::world_pose(e, poses);

            rendering::RenderableSnapshot snap;
            snap.model_matrix = pose.matrix;
            snap.world_position = pose.position();
            snap.entity_id = e.id();
            snap.mesh = mr.mesh;
            snap.material = mr.material;
            snap.layer = mr.layer;
            snap.cast_shadow = mr.cast_shadow;
            snap.receive_shadow = mr.receive_shadow;
            snap.receives_decals = mr.receives_decals;
            if (m_resources) {
                if (const auto* mesh = m_resources->get(mr.mesh)) {
                    snap.bounds = mesh->bounds;
                    snap.has_bounds = true;
                    snap.can_deform = !mesh->morphs.empty();
                    if (const auto skinned = m_cache->skinning.skin(ecs::Entity{e}, mr.mesh, *m_resources)) {
                        const auto body = QueryCache::world_pose(skinned->body.native(), poses);
                        snap.model_matrix = body.matrix;
                        snap.world_position = body.position();
                        snap.bounds = skinned->bounds;
                        snap.can_deform = true;
                        snap.first_joint = static_cast<u32>(out.joints.size());
                        snap.joint_count = static_cast<u32>(skinned->joints.size());
                        out.joints.insert(out.joints.end(), skinned->joints.begin(), skinned->joints.end());
                    }
                    if (!mesh->morphs.empty()) {
                        const auto offsets = morph_offsets(*mesh, morph_weights(ecs::Entity{e}, *mesh, *m_resources));
                        snap.first_offset = static_cast<u32>(out.offsets.size());
                        snap.offset_count = static_cast<u32>(offsets.size());
                        out.offsets.insert(out.offsets.end(), offsets.begin(), offsets.end());
                    }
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
