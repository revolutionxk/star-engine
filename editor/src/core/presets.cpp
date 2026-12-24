#include "presets.hpp"

#include "color.hpp"
#include "star/audio/components/reverb_zone.hpp"
#include "star/audio/components/sound_listener.hpp"
#include "star/audio/components/sound_source.hpp"
#include "star/ecs/components/camera.hpp"
#include "star/ecs/components/transform.hpp"
#include "star/navigation/components/navigation_agent.hpp"
#include "star/navigation/components/navigation_area.hpp"
#include "star/physics/components/collider.hpp"
#include "star/physics/components/rigid_body.hpp"
#include "star/physics/components/water.hpp"
#include "star/rendering/components/atmosphere.hpp"
#include "star/rendering/components/clouds.hpp"
#include "star/rendering/components/decal.hpp"
#include "star/rendering/components/fog.hpp"
#include "star/rendering/components/image_zone.hpp"
#include "star/rendering/components/indirect_light_volume.hpp"
#include "star/rendering/components/light.hpp"
#include "star/rendering/components/mesh_renderer.hpp"
#include "star/rendering/components/particles.hpp"
#include "star/rendering/components/reflection_probe.hpp"
#include "star/resources/resource_manager.hpp"
#include "star/scene/components/scatter.hpp"
#include "star/scene/components/terrain.hpp"
#include "star/ui/components/ui_screen.hpp"

namespace star::editor {
    using components::Collider;
    using components::Light;
    using components::RigidBody;
    using components::Transform;
    using MeshOf = Handle<resources::Mesh> (resources::ResourceManager::*)() const noexcept;

    template<typename... Components>
    static std::vector<SavedComponent> saved(Components... components) {
        return {{reflection::id_of<Components>(), std::move(components)}...};
    }

    static components::MeshRenderer renderer_of(const PresetSource& source, const MeshOf mesh) {
        return {.mesh = (source.resources.*mesh)(), .material = source.resources.default_material()};
    }

    static Preset shape(std::string name, const MeshOf mesh, const Vector3& scale = {1.0f, 1.0f, 1.0f}) {
        return {std::move(name), "box", [mesh, scale](const PresetSource& source) {
                    return saved(Transform{.scale = scale}, renderer_of(source, mesh));
                }};
    }

    static Preset falling(std::string name, const MeshOf mesh, const Collider& collider, const Vector3& scale) {
        return {std::move(name), "weight", [=](const PresetSource& source) {
                    return saved(Transform{.scale = scale}, renderer_of(source, mesh), RigidBody{}, collider);
                }};
    }

    static Preset solid(std::string name, const MeshOf mesh, const Collider& collider, const Vector3& scale) {
        return {std::move(name), "weight", [=](const PresetSource& source) {
                    return saved(Transform{.scale = scale}, renderer_of(source, mesh), collider);
                }};
    }

    static Preset lamp(std::string name, const Light::Type type, const f32 kelvin, const f32 intensity, const f32 range,
                       const f32 cone = 45.0f) {
        const auto tint = color_of_temperature(kelvin);
        const Light light{.type = type,
                          .color = {tint.x, tint.y, tint.z, 1.0f},
                          .intensity = intensity,
                          .range = range,
                          .inner_cone_angle_deg = cone * 0.65f,
                          .outer_cone_angle_deg = cone,
                          .cast_shadows = true};
        const auto rotation = type == Light::Type::Spot || type == Light::Type::Area
                                  ? Quaternion::looking_along(Vector3::down())
                                  : Quaternion{};
        return {std::move(name), "lightbulb",
                [light, rotation](const PresetSource&) { return saved(Transform{.rotation = rotation}, light); }};
    }

    static std::vector<SavedComponent> camera(const PresetSource& source) {
        auto camera = saved(Transform{}, components::Camera{});
        if (source.world.count<components::PrimaryCamera>() == 0)
            camera.push_back({reflection::id_of<components::PrimaryCamera>(), TagPresence{}});
        return camera;
    }

    static Preset effect(std::string name, const components::Particles& particles) {
        return {std::move(name), "sparkles",
                [particles](const PresetSource&) { return saved(Transform{}, particles); }};
    }

    static Preset decal(std::string name, const Vector3& way, const Vector3& size) {
        return {std::move(name), "stamp", [way, size](const PresetSource&) {
                    return saved(Transform{.rotation = Quaternion::looking_along(way)},
                                 components::Decal{.size = size});
                }};
    }

    static std::vector<Preset> effects() {
        using components::Particles;
        using Shape = Particles::Shape;
        using Sprite = Particles::Sprite;
        return {
            effect("Fire", {.rate = 55.0f,
                            .radius = 0.22f,
                            .angle = 6.0f,
                            .life = {0.5f, 1.1f},
                            .speed = {0.8f, 1.6f},
                            .size = {0.45f, 0.8f},
                            .spin = {-40.0f, 40.0f},
                            .size_over_life = {{{0.0f, 0.55f}, {0.35f, 1.0f}, {1.0f, 0.4f}}},
                            .color_over_life = {{{0.0f, {1.0f, 0.62f, 0.2f, 0.0f}},
                                                 {0.12f, {1.0f, 0.5f, 0.13f, 0.7f}},
                                                 {0.5f, {1.0f, 0.2f, 0.03f, 0.5f}},
                                                 {1.0f, {0.4f, 0.03f, 0.01f, 0.0f}}}},
                            .gravity = -0.12f,
                            .turbulence = 1.0f,
                            .turbulence_size = 0.7f,
                            .sprite = Sprite::Smoke,
                            .brightness = 1.4f,
                            .glow = 0.85f,
                            .breakup = 0.7f}),
            effect("Smoke", {.rate = 12.0f,
                             .radius = 0.2f,
                             .angle = 10.0f,
                             .life = {2.5f, 4.0f},
                             .speed = {0.7f, 1.1f},
                             .size = {0.8f, 1.2f},
                             .spin = {-14.0f, 14.0f},
                             .first_color = {0.25f, 0.25f, 0.27f, 1.0f},
                             .second_color = {0.4f, 0.39f, 0.39f, 1.0f},
                             .size_over_life = {{{0.0f, 0.5f}, {1.0f, 2.4f}}},
                             .color_over_life = {{{0.0f, {1.0f, 1.0f, 1.0f, 0.0f}},
                                                  {0.2f, {1.0f, 1.0f, 1.0f, 0.5f}},
                                                  {1.0f, {1.0f, 1.0f, 1.0f, 0.0f}}}},
                             .drag = 0.2f,
                             .wind = {0.4f, 0.6f, 0.0f},
                             .turbulence = 0.4f,
                             .turbulence_size = 1.2f,
                             .sprite = Sprite::Smoke,
                             .is_lit = true}),
            effect("Sparks", {.rate = 70.0f,
                              .burst = 40,
                              .duration = 1.5f,
                              .radius = 0.02f,
                              .angle = 38.0f,
                              .life = {0.7f, 1.6f},
                              .speed = {3.0f, 6.5f},
                              .size = {0.03f, 0.05f},
                              .color_over_life = {{{0.0f, {1.0f, 0.85f, 0.5f, 1.0f}},
                                                   {0.6f, {1.0f, 0.45f, 0.1f, 1.0f}},
                                                   {1.0f, {1.0f, 0.1f, 0.02f, 0.0f}}}},
                              .gravity = 1.0f,
                              .drag = 0.25f,
                              .collides = true,
                              .bounce = 0.45f,
                              .sprite = Sprite::Spark,
                              .facing = Particles::Facing::Movement,
                              .stretch = 0.035f,
                              .brightness = 12.0f,
                              .glow = 1.0f}),
            effect("Magic", {.rate = 90.0f,
                             .shape = Shape::Ring,
                             .radius = 0.7f,
                             .scatter = 0.3f,
                             .life = {1.0f, 2.0f},
                             .speed = {0.0f, 0.2f},
                             .size = {0.05f, 0.14f},
                             .first_color = {0.35f, 0.6f, 1.0f, 1.0f},
                             .second_color = {0.85f, 0.35f, 1.0f, 1.0f},
                             .size_over_life = {{{0.0f, 0.0f}, {0.2f, 1.0f}, {1.0f, 0.0f}}},
                             .gravity = -0.08f,
                             .swirl = 2.5f,
                             .pull = 1.2f,
                             .sprite = Sprite::Star,
                             .brightness = 7.0f,
                             .glow = 1.0f}),
            effect("Dust", {.rate = 25.0f,
                            .prewarms = true,
                            .shape = Shape::Box,
                            .box = {6.0f, 3.0f, 6.0f},
                            .scatter = 1.0f,
                            .life = {5.0f, 9.0f},
                            .speed = {0.02f, 0.1f},
                            .size = {0.008f, 0.02f},
                            .color_over_life = {{{0.0f, {1.0f, 1.0f, 1.0f, 0.0f}},
                                                 {0.3f, {1.0f, 1.0f, 1.0f, 0.6f}},
                                                 {1.0f, {1.0f, 1.0f, 1.0f, 0.0f}}}},
                            .turbulence = 0.05f,
                            .turbulence_size = 1.5f,
                            .is_lit = true}),
            effect("Rain", {.rate = 1200.0f,
                            .prewarms = true,
                            .shape = Shape::Box,
                            .box = {16.0f, 0.5f, 16.0f},
                            .life = {1.0f, 1.2f},
                            .speed = {-9.0f, -8.0f},
                            .size = {0.008f, 0.012f},
                            .color_over_life = {{{0.0f, {0.75f, 0.82f, 0.9f, 0.35f}}}},
                            .gravity = 0.3f,
                            .sprite = Sprite::Spark,
                            .facing = Particles::Facing::Movement,
                            .stretch = 0.03f,
                            .is_lit = true}),
            effect("Snow", {.rate = 350.0f,
                            .prewarms = true,
                            .shape = Shape::Box,
                            .box = {16.0f, 0.5f, 16.0f},
                            .scatter = 0.4f,
                            .life = {6.0f, 8.0f},
                            .speed = {0.0f, 0.2f},
                            .size = {0.02f, 0.05f},
                            .gravity = 0.07f,
                            .drag = 0.8f,
                            .turbulence = 0.6f,
                            .turbulence_size = 2.0f,
                            .sprite = Sprite::Flake,
                            .is_lit = true}),
        };
    }

    static std::vector<PresetGroup> make_groups() {
        using physics::ColliderShape;
        using resources::ResourceManager;
        constexpr auto CUBE = &ResourceManager::cube_mesh;
        constexpr auto SPHERE = &ResourceManager::sphere_mesh;
        constexpr auto PLANE = &ResourceManager::plane_mesh;
        constexpr Vector3 WHOLE{1.0f, 1.0f, 1.0f};

        return {
            {"Shapes",
             "box",
             {shape("Cube", CUBE), shape("Sphere", SPHERE), shape("Plane", PLANE, {10.0f, 1.0f, 10.0f}),
              shape("Wall", CUBE, {4.0f, 3.0f, 0.2f}), shape("Pillar", CUBE, {0.5f, 3.0f, 0.5f})}},
            {"Lights",
             "lightbulb",
             {lamp("Point light", Light::Type::Point, 6500.0f, 5.0f, 10.0f),
              lamp("Spot light", Light::Type::Spot, 6500.0f, 8.0f, 12.0f),
              lamp("Candle", Light::Type::Point, 1900.0f, 1.5f, 4.0f),
              lamp("Light bulb", Light::Type::Point, 2700.0f, 5.0f, 9.0f),
              lamp("Flashlight", Light::Type::Spot, 5600.0f, 14.0f, 25.0f, 18.0f),
              lamp("Stage light", Light::Type::Spot, 3200.0f, 20.0f, 18.0f, 28.0f),
              lamp("Area light", Light::Type::Area, 5600.0f, 8.0f, 12.0f),
              {"Indirect light", "grid-3x3",
               [](const PresetSource&) { return saved(Transform{}, components::IndirectLightVolume{}); }},
              {"Reflection probe", "aperture",
               [](const PresetSource&) { return saved(Transform{}, components::ReflectionProbe{}); }},
              {"Image zone", "palette",
               [](const PresetSource&) { return saved(Transform{}, components::ImageZone{}); }},
              {"Fog", "cloud-fog", [](const PresetSource&) { return saved(components::Fog{}); }, false},
              {"Clouds", "cloud", [](const PresetSource&) { return saved(components::Clouds{}); }, false}}},
            {"Effects", "sparkles", effects()},
            {"Ground",
             "mountain",
             {{"Terrain", "mountain", [](const PresetSource&) { return saved(components::Terrain{}); }, false},
              {"Water", "waves", [](const PresetSource&) { return saved(Transform{}, components::Water{}); }},
              {"Scattered objects", "trees", [](const PresetSource&) { return saved(components::Scatter{}); }, false}}},
            {"Decals",
             "stamp",
             {decal("Decal on the ground", Vector3::down(), {1.0f, 1.0f, 0.5f}),
              decal("Decal on a wall", Vector3::forward(), {1.0f, 1.0f, 0.5f})}},
            {"Physics",
             "weight",
             {falling("Crate", CUBE, {.half_extents = WHOLE, .friction = 0.6f}, {0.5f, 0.5f, 0.5f}),
              falling("Ball", SPHERE,
                      {.shape = ColliderShape::Sphere, .radius = 1.0f, .friction = 0.4f, .restitution = 0.7f},
                      {0.5f, 0.5f, 0.5f}),
              solid("Solid ground", CUBE, {.half_extents = WHOLE, .friction = 0.8f}, {10.0f, 0.25f, 10.0f}),
              solid("Solid wall", CUBE, {.half_extents = WHOLE}, {2.0f, 1.5f, 0.1f})}},
            {"Navigation",
             "route",
             {{"Navigation area", "route",
               [](const PresetSource&) { return saved(Transform{}, components::NavigationArea{}); }},
              {"Agent", "person-standing",
               [](const PresetSource&) { return saved(Transform{}, components::NavigationAgent{}); }}}},
            {"Sound",
             "volume-2",
             {{"Sound source", "volume-2",
               [](const PresetSource&) { return saved(Transform{}, components::SoundSource{}); }},
              {"Music", "audio-lines",
               [](const PresetSource&) {
                   return saved(
                       components::SoundSource{.mixer = resources::Mixer::Music, .loops = true, .is_3d = false});
               },
               false},
              {"Sound listener", "ear",
               [](const PresetSource&) { return saved(Transform{}, components::SoundListener{}); }},
              {"Reverb zone", "audio-waveform",
               [](const PresetSource&) { return saved(Transform{}, components::ReverbZone{}); }}}},
            {"Camera and screen",
             "camera",
             {{"Camera", "camera", camera},
              {"Screen", "monitor", [](const PresetSource&) { return saved(components::UiScreen{}); }, false}}},
        };
    }

    const Preset& empty_preset() {
        static const Preset preset{"Entity", "circle-dashed", [](const PresetSource&) { return saved(Transform{}); }};
        return preset;
    }

    const std::vector<PresetGroup>& preset_groups() {
        static const auto groups = make_groups();
        return groups;
    }

    const std::vector<SkyPreset>& sky_presets() {
        static const std::vector<SkyPreset> presets{
            {"Morning", "sun", 22.0f, 100.0f, 3.0f, 1.0f},     {"Midday", "sun", 62.0f, 40.0f, 2.0f, 1.0f},
            {"Golden hour", "sun", 5.0f, -165.0f, 3.5f, 1.0f}, {"Hazy day", "sun", 40.0f, 60.0f, 8.0f, 0.8f},
            {"Night", "moon", -14.0f, 150.0f, 2.0f, 1.0f},
        };
        return presets;
    }

    template<typename Component, typename... Others>
    static ecs::Entity first_with(const ecs::World& world) {
        ecs::Entity found;
        world.each<const Component, const Others...>([&found](const ecs::Entity& entity, const auto&...) {
            if (!found.is_valid())
                found = entity;
        });
        return found;
    }

    static ecs::Entity find_sun(const ecs::World& world) {
        ecs::Entity sun;
        world.each<const Light, const Transform>([&sun](const ecs::Entity& entity, const Light& light, const auto&) {
            if (!sun.is_valid() && light.type == Light::Type::Directional)
                sun = entity;
        });
        return sun;
    }

    template<typename Component, typename Change>
    static std::unique_ptr<Command> change(const ecs::Entity& entity, const Change& change) {
        auto after = *entity.get<Component>();
        change(after);
        return std::make_unique<SetComponentCommand>(entity, reflection::id_of<Component>(), *entity.get<Component>(),
                                                     std::move(after), "");
    }

    std::unique_ptr<Command> apply_sky(ecs::World& world, const ecs::Entity& root, const SkyPreset& preset) {
        const auto aim = [&preset](Transform& transform) {
            transform.rotation = Quaternion::from_euler(radians(-preset.height), radians(preset.heading), 0.0f);
        };
        const auto clear_air = [&preset](components::Atmosphere& air) { air.turbidity = preset.haze; };
        const auto shine = [&preset](Light& light) { light.intensity = preset.intensity; };

        std::vector<std::unique_ptr<Command>> steps;
        if (const auto sky = first_with<components::Atmosphere>(world); sky.is_valid()) {
            steps.push_back(change<components::Atmosphere>(sky, clear_air));
        } else {
            components::Atmosphere air;
            clear_air(air);
            steps.push_back(std::make_unique<CreateEntityCommand>(world, "Sky", root, "", saved(Transform{}, air)));
        }
        if (const auto sun = find_sun(world); sun.is_valid()) {
            steps.push_back(change<Transform>(sun, aim));
            steps.push_back(change<Light>(sun, shine));
        } else {
            Transform transform{.position = {0.0f, 8.0f, 0.0f}};
            Light light{.cast_shadows = true};
            aim(transform);
            shine(light);
            steps.push_back(std::make_unique<CreateEntityCommand>(world, "Sun", root, "", saved(transform, light)));
        }
        return std::make_unique<GroupCommand>(std::move(steps), preset.name + " sky");
    }
} // namespace star::editor
