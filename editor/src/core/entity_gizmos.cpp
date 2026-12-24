#include "entity_gizmos.hpp"

#include <algorithm>
#include <array>
#include <cmath>

#include "placement.hpp"
#include "selection.hpp"
#include "star/audio/components/reverb_zone.hpp"
#include "star/audio/components/sound_source.hpp"
#include "star/ecs/components/camera.hpp"
#include "star/ecs/components/transform.hpp"
#include "star/ecs/entity_path.hpp"
#include "star/ecs/world_transform.hpp"
#include "star/math/math.hpp"
#include "star/navigation/components/navigation_area.hpp"
#include "star/physics/components/joint.hpp"
#include "star/physics/components/vehicle.hpp"
#include "star/physics/components/water.hpp"
#include "star/rendering/components/decal.hpp"
#include "star/rendering/components/image_zone.hpp"
#include "star/rendering/components/indirect_light_volume.hpp"
#include "star/rendering/components/light.hpp"
#include "star/rendering/components/mesh_renderer.hpp"
#include "star/rendering/components/particles.hpp"
#include "star/rendering/components/reflection_probe.hpp"
#include "star/rendering/debug_renderer.hpp"
#include "star/resources/resource_manager.hpp"

namespace star::editor {
    constexpr Color4 VOLUME_COLOR{1.0f, 0.8f, 0.35f, 1.0f};
    constexpr Color4 PROBE_COLOR{0.45f, 0.7f, 1.0f, 1.0f};
    constexpr Color4 SOUND_COLOR{0.45f, 0.7f, 1.0f, 1.0f};
    constexpr Color4 CAMERA_COLOR{0.35f, 0.8f, 1.0f, 1.0f};
    constexpr Color4 EMITTER_COLOR{1.0f, 0.45f, 0.75f, 1.0f};
    constexpr Color4 SELECTED_COLOR{1.0f, 0.7f, 0.25f, 1.0f};
    constexpr Color4 AREA_COLOR{0.3f, 0.85f, 1.0f, 1.0f};
    constexpr f32 REACH_FILL = 0.05f;
    constexpr f32 VOLUME_FILL = 0.04f;
    constexpr f32 EMITTER_FILL = 0.15f;
    constexpr f32 EYE_RADIUS = 0.15f;
    constexpr f32 CAMERA_REACH = 6.0f;
    constexpr f32 SUN_RADIUS = 0.35f;
    constexpr f32 SUN_REACH = 1.7f;
    constexpr Color4 JOINT_COLOR{0.75f, 0.55f, 1.0f, 1.0f};
    constexpr f32 JOINT_RADIUS = 0.06f;
    constexpr f32 JOINT_REACH = 0.35f;
    constexpr f32 WHEEL_FILL = 0.12f;

    struct GizmoPen {
        rendering::DebugRenderer& debug;
        const resources::ResourceManager& resources;
        Vector3 eye;
    };

    static void draw_water(const ecs::Entity& entity, const components::Water& water, const GizmoPen& pen) {
        const auto place = ecs::world_position(entity);
        const Vector3 half{water.size.x * 0.5f, 0.0f, water.size.y * 0.5f};
        pen.debug.use_fill(0.0f);
        pen.debug.draw_aabb({place - half - Vector3{0.0f, water.depth, 0.0f}, place + half}, AREA_COLOR);
    }

    static void draw_wheel(const ecs::Entity& entity, const components::Wheel& wheel, const GizmoPen& pen) {
        const auto place = ecs::world_position(entity);
        const auto turn = ecs::world_rotation(entity);
        const auto axle = turn * Vector3::right();
        const auto up = turn * Vector3::up();
        pen.debug.use_fill(WHEEL_FILL);
        for (const f32 side : {-0.5f, 0.5f})
            pen.debug.draw_circle(place + axle * (wheel.width * side), axle, wheel.radius, JOINT_COLOR);
        pen.debug.use_fill(0.0f);
        pen.debug.draw_line(place - up * (wheel.travel * 0.5f), place + up * (wheel.travel * 0.5f), JOINT_COLOR);
    }

    static void draw_camera(const ecs::Entity& entity, const components::Camera& camera, const GizmoPen& pen) {
        const auto position = ecs::world_position(entity);
        const auto rotation = ecs::world_rotation(entity);
        const auto corners_at = [&](const f32 away) {
            const f32 up = std::tan(radians(camera.fov_y) * 0.5f) * away;
            const f32 side = up * camera.aspect_ratio;
            const auto at = [&](const f32 x, const f32 y) {
                return position + rotation * (Vector3::forward() * away + Vector3{x, y, 0.0f});
            };
            return std::array{at(-side, up), at(side, up), at(side, -up), at(-side, -up)};
        };
        const auto near_corners = corners_at(camera.near_plane);
        const auto far_corners = corners_at(std::min(camera.far_plane, camera.near_plane + CAMERA_REACH));
        pen.debug.use_fill(REACH_FILL);
        for (std::size_t i = 0; i < near_corners.size(); ++i) {
            const std::size_t next = (i + 1) % near_corners.size();
            pen.debug.draw_line(near_corners[i], near_corners[next], CAMERA_COLOR);
            pen.debug.draw_line(far_corners[i], far_corners[next], CAMERA_COLOR);
            pen.debug.draw_line(near_corners[i], far_corners[i], CAMERA_COLOR);
            pen.debug.draw_face(near_corners[i], near_corners[next], far_corners[next], CAMERA_COLOR);
            pen.debug.draw_face(near_corners[i], far_corners[next], far_corners[i], CAMERA_COLOR);
        }
        const auto top = (far_corners[0] + far_corners[1]) * 0.5f;
        const auto side = (far_corners[1] - far_corners[0]) * 0.06f;
        const auto tip = top + (far_corners[0] - far_corners[3]) * 0.09f;
        pen.debug.use_fill(1.0f);
        pen.debug.draw_face(top - side, top + side, tip, CAMERA_COLOR);
    }

    static void draw_light(const ecs::Entity& entity, const components::Light& light, const GizmoPen& pen) {
        const auto position = ecs::world_position(entity);
        const auto way = ecs::world_forward(entity);
        const Color4 color{std::max(light.color.r, 0.45f), std::max(light.color.g, 0.4f), std::max(light.color.b, 0.2f),
                           1.0f};
        pen.debug.use_fill(REACH_FILL);
        switch (light.type) {
            case components::Light::Type::Directional: {
                constexpr int RAYS = 4;
                const auto rotation = ecs::world_rotation(entity);
                pen.debug.use_fill(EMITTER_FILL);
                pen.debug.draw_circle(position, way, SUN_RADIUS, color);
                pen.debug.draw_arrow(position, position + way * SUN_REACH, color);
                for (int i = 0; i < RAYS; ++i) {
                    const f32 turn = radians(360.0f * static_cast<f32>(i) / RAYS);
                    const auto from =
                        position + rotation * Vector3{std::cos(turn) * SUN_RADIUS, std::sin(turn) * SUN_RADIUS, 0.0f};
                    pen.debug.draw_arrow(from, from + way * (SUN_REACH * 0.7f), color);
                }
                break;
            }
            case components::Light::Type::Area: {
                const auto rotation = ecs::world_rotation(entity);
                pen.debug.use_fill(EMITTER_FILL);
                pen.debug.draw_box(position, {light.width * 0.5f, light.height * 0.5f, 0.0f}, rotation, color);
                pen.debug.draw_arrow(position, position + way * std::max(light.width, light.height) * 0.5f, color);
                break;
            }
            case components::Light::Type::Point:
                pen.debug.draw_silhouette(position, light.range, pen.eye, color);
                break;
            case components::Light::Type::Spot: {
                const auto radius_of = [&](const f32 angle) { return std::tan(radians(angle)) * light.range; };
                pen.debug.draw_cone(position, way, light.range, radius_of(light.outer_cone_angle_deg), color);
                pen.debug.use_fill(0.0f);
                pen.debug.draw_circle(position + way * light.range, way, radius_of(light.inner_cone_angle_deg),
                                      {color.r, color.g, color.b, 0.4f});
                break;
            }
        }
    }

    static void draw_sound(const ecs::Entity& entity, const components::SoundSource& source, const GizmoPen& pen) {
        const auto* sound = pen.resources.get(source.sound);
        const bool decides = sound && !sound->is_plain_file;
        if (!(decides ? sound->is_3d : source.is_3d))
            return;
        const auto position = ecs::world_position(entity);
        pen.debug.use_fill(VOLUME_FILL);
        pen.debug.draw_silhouette(position, decides ? sound->distance : source.distance, pen.eye, SOUND_COLOR);
        pen.debug.use_fill(EMITTER_FILL);
        pen.debug.draw_silhouette(position, decides ? sound->radius : source.radius, pen.eye, SOUND_COLOR);
    }

    static void draw_emitter(const ecs::Entity& entity, const components::Particles& particles, const GizmoPen& pen) {
        using Shape = components::Particles::Shape;
        const auto position = ecs::world_position(entity);
        const auto rotation = ecs::world_rotation(entity);
        const auto up = rotation * Vector3::up();
        const f32 radius = particles.radius;
        pen.debug.use_fill(EMITTER_FILL);
        switch (particles.shape) {
            case Shape::Point:
                break;
            case Shape::Sphere:
                pen.debug.draw_silhouette(position, radius, pen.eye, EMITTER_COLOR);
                break;
            case Shape::Box:
                pen.debug.draw_box(position, particles.box * 0.5f, rotation, EMITTER_COLOR);
                break;
            case Shape::Dome:
            case Shape::Cone:
            case Shape::Ring:
                pen.debug.draw_circle(position, up, radius, EMITTER_COLOR);
                break;
        }
        pen.debug.draw_arrow(position, position + up * std::max(radius * 1.5f, 0.6f), EMITTER_COLOR);
    }

    static void draw_decal(const ecs::Entity& entity, const components::Decal& decal, const GizmoPen& pen) {
        const auto position = ecs::world_position(entity);
        const auto rotation = ecs::world_rotation(entity);
        const auto forward = rotation * Vector3::forward();
        pen.debug.use_fill(0.0f);
        pen.debug.draw_box(position, decal.size * 0.5f, rotation, EMITTER_COLOR);
        pen.debug.draw_arrow(position - forward * (decal.size.z * 0.5f + 0.35f),
                             position - forward * (decal.size.z * 0.5f), EMITTER_COLOR);
    }

    static ecs::Entity joined_to(const ecs::Entity& entity, const components::Joint& joint) {
        auto root = entity;
        while (root.parent().is_valid())
            root = root.parent();
        return joint.other.empty() ? ecs::Entity{} : ecs::find_by_path(root, entity, joint.other);
    }

    static void draw_joint(const ecs::Entity& entity, const components::Joint& joint, const GizmoPen& pen) {
        using physics::JointKind;
        const auto anchor = ecs::world_matrix(entity).transform_point(joint.anchor);
        const auto way = ecs::world_rotation(entity) * joint.axis;
        const auto axis = way.length() > 1e-4f ? way.normalized() : Vector3::up();
        const auto other = joined_to(entity, joint);
        pen.debug.use_fill(EMITTER_FILL);
        pen.debug.draw_silhouette(anchor, JOINT_RADIUS, pen.eye, JOINT_COLOR);
        if (other.is_valid())
            pen.debug.draw_line(anchor, ecs::world_position(other), JOINT_COLOR);
        if (joint.kind == JointKind::Hinge)
            pen.debug.draw_circle(anchor, axis, JOINT_REACH, JOINT_COLOR);
        if (joint.kind == JointKind::Hinge || joint.kind == JointKind::Slider)
            pen.debug.draw_arrow(anchor, anchor + axis * (JOINT_REACH * 1.6f), JOINT_COLOR);
        if (joint.kind == JointKind::Slider && joint.has_limits)
            pen.debug.draw_line(anchor + axis * joint.lowest, anchor + axis * joint.highest, JOINT_COLOR);
        if (joint.kind == JointKind::Ball && joint.has_limits)
            pen.debug.draw_cone(anchor, axis, JOINT_REACH,
                                JOINT_REACH * std::tan(radians(std::min(joint.swing, 80.0f))), JOINT_COLOR);
    }

    static void draw_volume(const ecs::Entity& entity, const Vector3& size, const f32 bottom, const Color4& color,
                            const GizmoPen& pen) {
        pen.debug.use_fill(VOLUME_FILL);
        pen.debug.draw_box(ecs::world_position(entity) + Vector3{0.0f, size.y * (0.5f + bottom), 0.0f}, size * 0.5f,
                           Quaternion::identity(), color);
    }

    void draw_entity_gizmos(const Selection& selection, const resources::ResourceManager& resources, const Vector3& eye,
                            rendering::DebugRenderer& debug) {
        const GizmoPen pen{debug, resources, eye};
        for (const auto& entity : selection.entities()) {
            if (!entity.has<components::Transform>())
                continue;
            if (const auto* camera = entity.get<components::Camera>())
                draw_camera(entity, *camera, pen);
            if (const auto* light = entity.get<components::Light>())
                draw_light(entity, *light, pen);
            if (const auto* source = entity.get<components::SoundSource>())
                draw_sound(entity, *source, pen);
            if (const auto* particles = entity.get<components::Particles>())
                draw_emitter(entity, *particles, pen);
            if (const auto* joint = entity.get<components::Joint>())
                draw_joint(entity, *joint, pen);
            if (const auto* decal = entity.get<components::Decal>())
                draw_decal(entity, *decal, pen);
            if (const auto* area = entity.get<components::NavigationArea>())
                draw_volume(entity, area->size, -0.5f, AREA_COLOR, pen);
            if (const auto* zone = entity.get<components::ReverbZone>(); zone && !zone->is_everywhere)
                draw_volume(entity, zone->size, 0.0f, SOUND_COLOR, pen);
            if (const auto* zone = entity.get<components::ImageZone>(); zone && !zone->is_everywhere)
                draw_volume(entity, zone->size, 0.0f, AREA_COLOR, pen);
            if (const auto* water = entity.get<components::Water>())
                draw_water(entity, *water, pen);
            if (const auto* wheel = entity.get<components::Wheel>())
                draw_wheel(entity, *wheel, pen);
            if (const auto* volume = entity.get<components::IndirectLightVolume>())
                draw_volume(entity, volume->size, 0.0f, VOLUME_COLOR, pen);
            if (const auto* probe = entity.get<components::ReflectionProbe>()) {
                draw_volume(entity, probe->size, 0.0f, PROBE_COLOR, pen);
                debug.use_fill(EMITTER_FILL);
                debug.draw_silhouette(ecs::world_position(entity) + Vector3{0.0f, probe->height, 0.0f}, EYE_RADIUS, eye,
                                      PROBE_COLOR);
            }
        }
        debug.use_fill(0.0f);
    }

    void draw_selected_bounds(const Selection& selection, const resources::ResourceManager& resources,
                              rendering::DebugRenderer& debug) {
        const auto selected = selection.entities();
        if (selected.size() < 2)
            return;
        for (const auto& entity : selected) {
            const auto* renderer = entity.get<components::MeshRenderer>();
            const auto* mesh = renderer ? resources.get(renderer->mesh) : nullptr;
            const auto bounds = mesh ? mesh->bounds : bounds_of(entity, resources);
            const auto place =
                mesh ? components::Transform::from_matrix(ecs::world_matrix(entity)) : components::Transform{};
            const Vector3 center = place.position + place.rotation * (bounds.center() * place.scale);
            debug.draw_corners(center, bounds.half_extents() * place.scale, place.rotation, SELECTED_COLOR);
        }
    }
} // namespace star::editor
