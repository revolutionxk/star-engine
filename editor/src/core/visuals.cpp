#include "visuals.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <initializer_list>
#include <string>

#include "star/animation/components/animator.hpp"
#include "star/animation/components/attachment.hpp"
#include "star/audio/components/reverb_zone.hpp"
#include "star/audio/components/sound_listener.hpp"
#include "star/audio/components/sound_source.hpp"
#include "star/core/json_file.hpp"
#include "star/core/text.hpp"
#include "star/ecs/components/camera.hpp"
#include "star/math/json.hpp"
#include "star/navigation/components/navigation_area.hpp"
#include "star/physics/components/character_controller.hpp"
#include "star/physics/components/joint.hpp"
#include "star/physics/components/rigid_body.hpp"
#include "star/physics/components/vehicle.hpp"
#include "star/physics/components/water.hpp"
#include "star/project/project.hpp"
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
#include "star/resources/material_asset.hpp"
#include "star/resources/sound/sound.hpp"
#include "star/scene/components/scatter.hpp"
#include "star/scene/components/terrain.hpp"
#include "star/ui/components/ui_screen.hpp"
#include "star/ui/dom.hpp"

namespace star::editor {
    std::string readable_name(const std::string_view type_name) {
        if (type_name == "UiScreen")
            return "Screen";
        std::string name;
        for (const char c : type_name.substr(type_name.rfind('.') + 1)) {
            const auto byte = static_cast<unsigned char>(c);
            if (std::isupper(byte) && !name.empty())
                name += ' ';
            name += name.empty() ? c : static_cast<char>(std::tolower(byte));
        }
        return name;
    }

    Visual visual_of(const ecs::Entity& entity) {
        if (entity.has<components::Camera>())
            return {"camera", "o"};
        if (const auto* light = entity.get<components::Light>())
            return {light->type == components::Light::Type::Directional ? "sun" : "lightbulb", "g"};
        if (entity.has<components::Atmosphere>())
            return {"globe", "b"};
        if (entity.has<components::Fog>())
            return {"cloud-fog", "a"};
        if (entity.has<components::Clouds>())
            return {"cloud", "b"};
        if (entity.has<components::Particles>())
            return {"sparkles", "o"};
        if (entity.has<components::Terrain>())
            return {"mountain", "o"};
        if (entity.has<components::Scatter>())
            return {"trees", "g"};
        if (entity.has<components::Water>())
            return {"waves", "b"};
        if (entity.has<components::Vehicle>())
            return {"car", "m"};
        if (entity.has<components::Wheel>())
            return {"life-buoy", "m"};
        if (entity.has<components::Decal>())
            return {"stamp", "o"};
        if (entity.has<components::NavigationArea>())
            return {"route", "b"};
        if (entity.has<components::IndirectLightVolume>())
            return {"grid-3x3", "g"};
        if (entity.has<components::ImageZone>())
            return {"palette", "m"};
        if (entity.has<components::ReflectionProbe>())
            return {"aperture", "b"};
        if (entity.has<components::UiScreen>())
            return {"monitor", "b"};
        if (entity.has<components::Animator>())
            return {"person-standing", "k"};
        if (entity.has<components::Attachment>())
            return {"bone", "k"};
        if (entity.has<components::MeshRenderer>())
            return {"box", "k"};
        if (entity.has<components::CharacterController>())
            return {"person-standing", "m"};
        if (entity.has<components::RigidBody>())
            return {"weight", "m"};
        if (entity.has<components::Joint>())
            return {"link", "m"};
        if (entity.has<components::SoundSource>())
            return {"volume-2", "b"};
        if (entity.has<components::ReverbZone>())
            return {"audio-waveform", "b"};
        if (entity.has<components::SoundListener>())
            return {"ear", "b"};
        return {"circle-dashed", "a"};
    }

    Visual visual_of_component(const std::string_view name) {
        if (name == "Transform")
            return {"axis-3d", "a"};
        if (name == "Camera" || name == "PrimaryCamera")
            return {"camera", "o"};
        if (name == "Light")
            return {"lightbulb", "g"};
        if (name == "Atmosphere")
            return {"globe", "b"};
        if (name == "Fog")
            return {"cloud-fog", "a"};
        if (name == "Clouds")
            return {"cloud", "b"};
        if (name == "Particles")
            return {"sparkles", "o"};
        if (name == "Terrain")
            return {"mountain", "o"};
        if (name == "Grass")
            return {"sprout", "g"};
        if (name == "Scatter")
            return {"trees", "g"};
        if (name == "Water")
            return {"waves", "b"};
        if (name == "Vehicle")
            return {"car", "m"};
        if (name == "Wheel")
            return {"life-buoy", "m"};
        if (name == "Decal")
            return {"stamp", "o"};
        if (name == "NavigationArea" || name == "NavigationAgent")
            return {"route", "b"};
        if (name == "Networked")
            return {"globe", "g"};
        if (name == "IndirectLightVolume")
            return {"grid-3x3", "g"};
        if (name == "ImageZone")
            return {"palette", "m"};
        if (name == "ReflectionProbe")
            return {"aperture", "b"};
        if (name == "UiScreen")
            return {"monitor", "b"};
        if (name == "MeshRenderer")
            return {"box", "k"};
        if (name == "MaterialInstance")
            return {"palette", "k"};
        if (name == "Animator")
            return {"person-standing", "k"};
        if (name == "Attachment")
            return {"bone", "k"};
        if (name == "Morphs")
            return {"sliders-horizontal", "k"};
        if (name == "RigidBody")
            return {"weight", "m"};
        if (name == "Joint")
            return {"link", "m"};
        if (name == "Ragdoll")
            return {"person-standing", "m"};
        if (name == "Collider")
            return {"component", "m"};
        if (name == "CharacterController")
            return {"person-standing", "m"};
        if (name == "SoundSource")
            return {"volume-2", "b"};
        if (name == "ReverbZone")
            return {"audio-waveform", "b"};
        if (name == "SoundListener")
            return {"ear", "b"};
        return {"file-code", "o"};
    }

    std::string_view category_of_component(const std::string_view name) {
        if (name == "RigidBody" || name == "Collider" || name == "CharacterController" || name == "Joint" ||
            name == "Ragdoll" || name == "Vehicle" || name == "Wheel")
            return "Physics";
        if (name == "UiScreen")
            return "Interface";
        if (name == "Animator" || name == "Attachment" || name == "Morphs")
            return "Animation";
        if (name == "SoundSource" || name == "SoundListener" || name == "ReverbZone")
            return "Sound";
        if (name == "MeshRenderer" || name == "MaterialInstance" || name == "Light" || name == "Atmosphere" ||
            name == "Fog" || name == "IndirectLightVolume" || name == "ReflectionProbe" || name == "ImageZone" ||
            name == "Camera" || name == "PrimaryCamera" || name == "Particles" || name == "Decal" || name == "Clouds" ||
            name == "Terrain" || name == "Grass" || name == "Scatter" || name == "Water")
            return "Rendering";
        if (name == "NavigationArea" || name == "NavigationAgent")
            return "Navigation";
        if (name == "Networked")
            return "Network";
        return "Scripts";
    }

    Visual visual_of_group(const std::string_view name) {
        if (name == "Image")
            return {"image", "g"};
        if (name == "Bloom")
            return {"sparkles", "g"};
        if (name == "Edges")
            return {"layers", "o"};
        if (name == "Contact shadows")
            return {"moon", "a"};
        if (name == "Reflections")
            return {"globe", "b"};
        if (name == "Shadows")
            return {"sun", "k"};
        return {"sliders-horizontal", "a"};
    }

    Visual visual_of_file(const std::string_view name, const bool is_folder) {
        if (is_folder)
            return {"folder", "a"};

        const auto extension = lowercase(std::filesystem::path{name}.extension().string());
        const auto is_any = [&extension](const std::initializer_list<std::string_view> options) {
            return std::ranges::find(options, extension) != options.end();
        };
        if (is_any({project::layout::SCENE_EXTENSION}))
            return {"clapperboard", "o"};
        if (is_any({project::layout::PREFAB_EXTENSION}))
            return {"package", "b"};
        if (is_any({project::layout::MATERIAL_EXTENSION}))
            return {"palette", "k"};
        if (is_any({project::layout::SHADER_EXTENSION}))
            return {"sparkles", "m"};
        if (is_any({project::layout::GRAPH_EXTENSION}))
            return {"workflow", "o"};
        if (is_any({project::layout::TERRAIN_EXTENSION}))
            return {"mountain", "o"};
        if (is_any({project::layout::SOUND_EXTENSION}))
            return {"audio-waveform", "b"};
        if (resources::is_sound_file(name))
            return {"audio-lines", "b"};
        if (is_any({".gltf", ".glb", ".obj", ".fbx"}))
            return {"box", "k"};
        if (is_any({".cube"}))
            return {"palette", "m"};
        if (is_any({".hdr", ".exr"}))
            return {"globe", "b"};
        if (is_any({".png", ".jpg", ".jpeg", ".tga", ".bmp"}))
            return {"image", "g"};
        if (is_any({".rml", ".rcss", ".scss", ".css"}))
            return {"monitor", "b"};
        return {"file", "a"};
    }

    Visual visual_of_node(const resources::GraphNodeBody& body) {
        return std::visit(
            []<typename T>(const T&) -> Visual {
                if constexpr (std::is_same_v<T, resources::ClipNode>)
                    return {"person-standing", "k"};
                else if constexpr (std::is_same_v<T, resources::MachineNode>)
                    return {"workflow", "o"};
                else if constexpr (std::is_same_v<T, resources::LayerNode>)
                    return {"layers", "m"};
                else if constexpr (std::is_same_v<T, resources::LookNode>)
                    return {"eye", "g"};
                else if constexpr (std::is_same_v<T, resources::ReachNode>)
                    return {"hand", "g"};
                else
                    return {"spline", "b"};
            },
            body);
    }

    Visual visual_of_parameter(const resources::GraphParameter::Kind kind) {
        using Kind = resources::GraphParameter::Kind;
        switch (kind) {
            case Kind::Number:
                return {"hash", "o"};
            case Kind::Switch:
                return {"toggle-right", "b"};
            case Kind::Trigger:
                return {"zap", "g"};
            case Kind::Point:
                return {"crosshair", "k"};
        }
        return {"hash", "o"};
    }

    std::string look_of_material(const std::filesystem::path& file) {
        const auto document = read_json(file);
        if (!document || !document->is_object())
            return {};
        const auto& material = resources::material_body(*document);
        const auto tint = material.value("albedo_color", Vector4{1.0f, 1.0f, 1.0f, 1.0f});
        const f32 metal = material.value("metallic", 0.0f);
        const auto shade = [&tint](const f32 light, const f32 white) {
            const auto channel = [&](const f32 value) { return std::sqrt(value) * light + white; };
            return ui::css_color({channel(tint.x), channel(tint.y), channel(tint.z), 1.0f});
        };
        return "radial-gradient(circle farthest-corner at 34% 28%, " + shade(1.0f, 0.25f + 0.35f * metal) + ", " +
               shade(0.95f - 0.35f * metal, 0.0f) + " 40%, " + shade(0.35f, 0.0f) + ")";
    }
} // namespace star::editor
