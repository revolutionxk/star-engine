#pragma once

#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "star/resources/texture/texture.hpp"

namespace star::resources {
    struct Material;
    struct RawMaterial;
    struct RawModel;
    class ResourceManager;

    struct TextureReference {
        std::string name;
        TextureUse use{TextureUse::Color};
    };

    [[nodiscard]] std::vector<TextureReference> material_textures(const nlohmann::json& document);

    [[nodiscard]] nlohmann::json material_to_json(const Material& material, const ResourceManager& resources);
    [[nodiscard]] nlohmann::json material_to_json(const RawMaterial& material, const RawModel& model);
    void material_from_json(const nlohmann::json& document, Material& material, ResourceManager& resources);
} // namespace star::resources
