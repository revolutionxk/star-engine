#include "visuals.hpp"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <initializer_list>
#include <string>

#include "star/ecs/components/camera.hpp"
#include "star/physics/components/rigid_body.hpp"
#include "star/project/project.hpp"
#include "star/rendering/components/atmosphere.hpp"
#include "star/rendering/components/light.hpp"
#include "star/rendering/components/mesh_renderer.hpp"
#include "star/ui/components/ui_screen.hpp"

namespace star::editor {
    std::string readable_name(const std::string_view type_name) {
        if (type_name == "UiScreen")
            return "Screen";
        std::string name;
        for (const char c : type_name) {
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
        if (entity.has<components::UiScreen>())
            return {"monitor", "b"};
        if (entity.has<components::MeshRenderer>())
            return {"box", "k"};
        if (entity.has<components::RigidBody>())
            return {"weight", "m"};
        return {"circle-dashed", "a"};
    }

    Visual visual_of_component(const std::string_view name) {
        if (name == "Transform")
            return {"axis-3d", "a"};
        if (name == "Camera")
            return {"camera", "o"};
        if (name == "Light")
            return {"lightbulb", "g"};
        if (name == "Atmosphere")
            return {"globe", "b"};
        if (name == "UiScreen")
            return {"monitor", "b"};
        if (name == "MeshRenderer")
            return {"box", "k"};
        if (name == "MaterialInstance")
            return {"palette", "k"};
        if (name == "RigidBody")
            return {"weight", "m"};
        if (name == "Collider")
            return {"component", "m"};
        return {"tag", "a"};
    }

    std::string_view category_of_component(const std::string_view name) {
        if (name == "RigidBody" || name == "Collider")
            return "Physics";
        if (name == "UiScreen")
            return "Interface";
        if (name == "MeshRenderer" || name == "MaterialInstance" || name == "Light" || name == "Atmosphere" ||
            name == "Camera")
            return "Rendering";
        return "Game";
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

        auto extension = std::filesystem::path{name}.extension().string();
        std::ranges::transform(extension, extension.begin(),
                               [](const unsigned char c) { return static_cast<char>(std::tolower(c)); });
        const auto is_any = [&extension](const std::initializer_list<std::string_view> options) {
            return std::ranges::find(options, extension) != options.end();
        };
        if (is_any({project::layout::SCENE_EXTENSION}))
            return {"clapperboard", "o"};
        if (is_any({project::layout::MATERIAL_EXTENSION}))
            return {"palette", "k"};
        if (is_any({".gltf", ".glb", ".obj", ".fbx"}))
            return {"box", "k"};
        if (is_any({".hdr", ".exr"}))
            return {"globe", "b"};
        if (is_any({".png", ".jpg", ".jpeg", ".tga", ".bmp"}))
            return {"image", "g"};
        if (is_any({".rml", ".rcss"}))
            return {"monitor", "b"};
        return {"file", "a"};
    }
} // namespace star::editor
