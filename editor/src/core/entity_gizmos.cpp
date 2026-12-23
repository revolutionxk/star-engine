#include "entity_gizmos.hpp"

#include <algorithm>
#include <cmath>

#include "star/audio/components/sound_source.hpp"
#include "star/ecs/components/camera.hpp"
#include "star/ecs/components/transform.hpp"
#include "star/ecs/world_transform.hpp"
#include "star/math/math.hpp"
#include "star/physics/components/character_controller.hpp"
#include "star/rendering/components/indirect_light_volume.hpp"
#include "star/rendering/components/light.hpp"
#include "star/rendering/components/reflection_probe.hpp"
#include "star/rendering/debug_renderer.hpp"
#include "star/resources/resource_manager.hpp"
#include "star/scene/scene.hpp"

namespace star::editor {
    constexpr f32 DEG2RAD = 0.01745329252f;
    constexpr Color4 VOLUME_COLOR{1.0f, 0.8f, 0.35f, 1.0f};
    constexpr Color4 PROBE_COLOR{0.45f, 0.7f, 1.0f, 1.0f};
    constexpr Color4 SOUND_COLOR{0.45f, 0.7f, 1.0f, 1.0f};
    constexpr Color4 BODY_COLOR{0.55f, 0.9f, 0.55f, 1.0f};
    constexpr f32 EYE_RADIUS = 0.15f;

    static void perpendicular_basis(const Vector3& n, Vector3& a, Vector3& b) {
        const Vector3 seed = std::abs(n.y) < 0.99f ? Vector3::up() : Vector3::right();
        a = n.cross(seed).normalized();
        b = n.cross(a).normalized();
    }

    static void draw_camera(const ecs::Entity& entity, const components::Camera& camera,
                            rendering::DebugRenderer& debug, const bool selected) {
        const Vector3 position = ecs::world_position(entity);
        const Quaternion rotation = ecs::world_rotation(entity);
        const Vector3 fwd = (rotation * Vector3::forward()).normalized();
        const Vector3 right = (rotation * Vector3::right()).normalized();
        const Vector3 up = (rotation * Vector3::up()).normalized();

        const Color4 color = selected ? Color4{1.0f, 0.85f, 0.2f, 1.0f} : Color4{0.35f, 0.8f, 1.0f, 1.0f};

        const f32 tan_half = std::tan(camera.fov_y * DEG2RAD * 0.5f);
        const f32 n = camera.near_plane;
        const f32 f = std::min(camera.far_plane, n + 6.0f);
        const f32 hn = tan_half * n, wn = hn * camera.aspect_ratio;
        const f32 hf = tan_half * f, wf = hf * camera.aspect_ratio;

        const Vector3 cn = position + fwd * n;
        const Vector3 cf = position + fwd * f;

        const Vector3 near_c[4] = {cn + up * hn - right * wn, cn + up * hn + right * wn, cn - up * hn + right * wn,
                                   cn - up * hn - right * wn};
        const Vector3 far_c[4] = {cf + up * hf - right * wf, cf + up * hf + right * wf, cf - up * hf + right * wf,
                                  cf - up * hf - right * wf};

        for (int i = 0; i < 4; ++i) {
            debug.draw_line(near_c[i], near_c[(i + 1) % 4], color);
            debug.draw_line(far_c[i], far_c[(i + 1) % 4], color);
            debug.draw_line(near_c[i], far_c[i], color);
            debug.draw_line(position, near_c[i], color);
        }

        debug.draw_box(position - fwd * 0.16f, Vector3{0.17f, 0.12f, 0.15f}, rotation, color);
        const Vector3 fin = cn + up * (hn * 1.5f);
        debug.draw_line(near_c[0], fin, color);
        debug.draw_line(near_c[1], fin, color);
    }

    static void draw_light(const ecs::Entity& entity, const components::Light& light, rendering::DebugRenderer& debug,
                           const bool selected) {
        const Vector3 position = ecs::world_position(entity);
        const Vector3 dir = ecs::world_forward(entity);

        const Color4 color = selected ? Color4{1.0f, 0.9f, 0.35f, 1.0f}
                                      : Color4{std::max(light.color.r, 0.45f), std::max(light.color.g, 0.4f),
                                               std::max(light.color.b, 0.2f), 1.0f};

        switch (light.type) {
            case components::Light::Type::Directional: {
                Vector3 a, b;
                perpendicular_basis(dir, a, b);
                constexpr f32 length = 1.7f;
                debug.draw_ray(position, dir, length, color);
                for (int k = 0; k < 4; ++k) {
                    constexpr f32 radius = 0.3f;
                    const f32 ang = static_cast<f32>(k) * 1.57079633f;
                    const Vector3 o = position + a * (std::cos(ang) * radius) + b * (std::sin(ang) * radius);
                    debug.draw_ray(o, dir, length, color);
                }
                break;
            }
            case components::Light::Type::Point: {
                debug.draw_sphere(position, light.range, color, 24);
                break;
            }
            case components::Light::Type::Spot: {
                const f32 half = light.outer_cone_angle_deg * DEG2RAD;
                const f32 length = light.range;
                const f32 base_r = std::tan(half) * length;
                const Vector3 base = position + dir * length;
                Vector3 a, b;
                perpendicular_basis(dir, a, b);

                constexpr int SEG = 24;
                Vector3 prev{};
                for (int k = 0; k <= SEG; ++k) {
                    const f32 ang = static_cast<f32>(k) / SEG * 6.28318531f;
                    const Vector3 p = base + a * (std::cos(ang) * base_r) + b * (std::sin(ang) * base_r);
                    if (k > 0)
                        debug.draw_line(prev, p, color);
                    if (k % 6 == 0)
                        debug.draw_line(position, p, color);
                    prev = p;
                }
                break;
            }
        }
    }

    static void draw_character(const ecs::Entity& entity, const components::CharacterController& controller,
                               rendering::DebugRenderer& debug) {
        constexpr int SEGMENTS = 24;
        const Vector3 feet = ecs::world_position(entity);
        const f32 radius = controller.radius;
        const f32 low = radius;
        const f32 high = std::max(controller.height - radius, low);
        const auto ring = [&](const f32 height, const f32 angle, const Vector3& a, const Vector3& b) {
            return feet + Vector3{0.0f, height, 0.0f} + (a * std::cos(angle) + b * std::sin(angle)) * radius;
        };
        const Vector3 x = Vector3::right(), y = Vector3::up(), z{0.0f, 0.0f, 1.0f};
        for (int i = 0; i < SEGMENTS; ++i) {
            const f32 from = static_cast<f32>(i) / SEGMENTS * 2.0f * math::Constantsf::pi;
            const f32 to = static_cast<f32>(i + 1) / SEGMENTS * 2.0f * math::Constantsf::pi;
            debug.draw_line(ring(low, from, x, z), ring(low, to, x, z), BODY_COLOR);
            debug.draw_line(ring(high, from, x, z), ring(high, to, x, z), BODY_COLOR);
            const f32 cap = i < SEGMENTS / 2 ? high : low;
            debug.draw_line(ring(cap, from, x, y), ring(cap, to, x, y), BODY_COLOR);
            debug.draw_line(ring(cap, from, z, y), ring(cap, to, z, y), BODY_COLOR);
        }
        for (const Vector3& side : {x, x * -1.0f, z, z * -1.0f})
            debug.draw_line(feet + side * radius + y * low, feet + side * radius + y * high, BODY_COLOR);
    }

    static void draw_sound(const ecs::Entity& entity, const components::SoundSource& source,
                           const resources::ResourceManager& resources, rendering::DebugRenderer& debug) {
        const auto* sound = resources.get(source.sound);
        const bool decides = sound && !sound->is_plain_file;
        if (!(decides ? sound->is_3d : source.is_3d))
            return;
        const Vector3 position = ecs::world_position(entity);
        debug.draw_sphere(position, decides ? sound->radius : source.radius, SOUND_COLOR, 24);
        debug.draw_sphere(position, decides ? sound->distance : source.distance, SOUND_COLOR, 48);
    }

    void draw_entity_gizmos(const scene::Scene& scene, const resources::ResourceManager& resources,
                            rendering::DebugRenderer& debug, const ecs::Entity& selected) {
        scene.world().each<const components::Camera, const components::Transform>(
            [&](const ecs::Entity& entity, const components::Camera& camera, const components::Transform&) {
                draw_camera(entity, camera, debug, entity == selected);
            });
        scene.world().each<const components::Light, const components::Transform>(
            [&](const ecs::Entity& entity, const components::Light& light, const components::Transform&) {
                draw_light(entity, light, debug, entity == selected);
            });
        if (const auto* controller = selected.is_valid() ? selected.get<components::CharacterController>() : nullptr)
            draw_character(selected, *controller, debug);
        if (const auto* source = selected.is_valid() ? selected.get<components::SoundSource>() : nullptr)
            draw_sound(selected, *source, resources, debug);
        if (const auto* volume = selected.is_valid() ? selected.get<components::IndirectLightVolume>() : nullptr)
            debug.draw_box(ecs::world_position(selected) + Vector3{0.0f, volume->size.y * 0.5f, 0.0f},
                           volume->size * 0.5f, Quaternion{0.0f, 0.0f, 0.0f, 1.0f}, VOLUME_COLOR);
        if (const auto* probe = selected.is_valid() ? selected.get<components::ReflectionProbe>() : nullptr) {
            const Vector3 floor = ecs::world_position(selected);
            debug.draw_box(floor + Vector3{0.0f, probe->size.y * 0.5f, 0.0f}, probe->size * 0.5f,
                           Quaternion{0.0f, 0.0f, 0.0f, 1.0f}, PROBE_COLOR);
            debug.draw_sphere(floor + Vector3{0.0f, probe->height, 0.0f}, EYE_RADIUS, PROBE_COLOR);
        }
    }
} // namespace star::editor
