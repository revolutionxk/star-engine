#include "star/resources/material_asset.hpp"

#include <algorithm>
#include <array>

#include "star/core/logger.hpp"
#include "star/math/json.hpp"
#include "star/resources/material/material.hpp"
#include "star/resources/raw_assets.hpp"
#include "star/resources/resource_manager.hpp"

namespace star::resources {
    constexpr const char* MATERIAL_KEY = "star_material";

    struct TextureSlot {
        const char* key;
        Handle<Texture> Material::* texture;
        i32 RawMaterial::* raw_texture;
        TextureUse use;
    };

    constexpr std::array TEXTURE_SLOTS{
        TextureSlot{"albedo_texture", &Material::albedo_texture, &RawMaterial::albedo_texture, TextureUse::Color},
        TextureSlot{"normal_texture", &Material::normal_texture, &RawMaterial::normal_texture, TextureUse::Data},
        TextureSlot{"metallic_roughness_texture", &Material::metallic_roughness_texture,
                    &RawMaterial::metallic_roughness_texture, TextureUse::Data},
        TextureSlot{"occlusion_texture", &Material::occlusion_texture, &RawMaterial::occlusion_texture,
                    TextureUse::Data},
        TextureSlot{"emissive_texture", &Material::emissive_texture, &RawMaterial::emissive_texture, TextureUse::Color},
    };

    constexpr std::array<const char*, 3> ALPHA_MODES{"opaque", "mask", "blend"};

    static AlphaMode alpha_mode_named(const std::string& name) {
        const auto found = std::ranges::find(ALPHA_MODES, name);
        return found == ALPHA_MODES.end() ? AlphaMode::Opaque : static_cast<AlphaMode>(found - ALPHA_MODES.begin());
    }

    template<typename Surface>
    static void write_surface(nlohmann::json& body, const Surface& material) {
        body["albedo_color"] = material.albedo_color;
        body["emissive_color"] = material.emissive_color;
        body["emissive_strength"] = material.emissive_strength;
        body["metallic"] = material.metallic;
        body["roughness"] = material.roughness;
        body["normal_scale"] = material.normal_scale;
        body["occlusion_strength"] = material.occlusion_strength;
        body["clearcoat"] = material.clearcoat;
        body["clearcoat_roughness"] = material.clearcoat_roughness;
        body["alpha_mode"] = ALPHA_MODES[static_cast<std::size_t>(material.alpha_mode)];
        body["alpha_cutoff"] = material.alpha_cutoff;
        body["double_sided"] = material.double_sided;
    }

    static void read_surface(const nlohmann::json& body, Material& material) {
        material.albedo_color = body.value("albedo_color", material.albedo_color);
        material.emissive_color = body.value("emissive_color", material.emissive_color);
        material.emissive_strength = body.value("emissive_strength", material.emissive_strength);
        material.metallic = body.value("metallic", material.metallic);
        material.roughness = body.value("roughness", material.roughness);
        material.normal_scale = body.value("normal_scale", material.normal_scale);
        material.occlusion_strength = body.value("occlusion_strength", material.occlusion_strength);
        material.clearcoat = body.value("clearcoat", material.clearcoat);
        material.clearcoat_roughness = body.value("clearcoat_roughness", material.clearcoat_roughness);
        material.alpha_mode = alpha_mode_named(body.value("alpha_mode", std::string{}));
        material.alpha_cutoff = body.value("alpha_cutoff", material.alpha_cutoff);
        material.double_sided = body.value("double_sided", material.double_sided);
    }

    const nlohmann::json& material_body(const nlohmann::json& document) {
        return document.contains(MATERIAL_KEY) ? document[MATERIAL_KEY] : document;
    }

    std::vector<TextureReference> material_textures(const nlohmann::json& document) {
        const nlohmann::json& body = material_body(document);
        std::vector<TextureReference> textures;
        for (const auto& slot : TEXTURE_SLOTS)
            if (auto name = body.value(slot.key, std::string{}); !name.empty())
                textures.push_back({std::move(name), slot.use});
        return textures;
    }

    nlohmann::json material_to_json(const Material& material, const ResourceManager& resources) {
        nlohmann::json body;
        body["shader"] = resources.id_of(material.shader).name;
        write_surface(body, material);
        for (const auto& slot : TEXTURE_SLOTS)
            body[slot.key] = resources.id_of(material.*slot.texture).name;
        return {{MATERIAL_KEY, std::move(body)}};
    }

    nlohmann::json material_to_json(const RawMaterial& material, const RawModel& model) {
        nlohmann::json body;
        write_surface(body, material);
        for (const auto& slot : TEXTURE_SLOTS) {
            const i32 index = material.*slot.raw_texture;
            body[slot.key] = index >= 0 ? model.textures[static_cast<std::size_t>(index)].name : std::string{};
        }
        return {{MATERIAL_KEY, std::move(body)}};
    }

    Material material_from_json(const nlohmann::json& document, ResourceManager& resources) {
        const nlohmann::json& body = material_body(document);

        Material material;
        const auto shader = resources.find<Shader>(body.value("shader", std::string{}));
        material.shader = shader.is_valid() ? shader : resources.default_shader();
        read_surface(body, material);

        for (const auto& slot : TEXTURE_SLOTS) {
            const AssetId id{.name = body.value(slot.key, std::string{})};
            if (id.is_empty())
                continue;
            if (const auto texture = resources.load_texture(id, slot.use)) {
                material.*slot.texture = *texture;
            } else {
                material.*slot.texture = resources.missing<Texture>(id);
                STAR_LOG_WARN(LogCategory::Resources, "A material is without its {}. {}", slot.key,
                              describe(texture.error()));
            }
        }
        return material;
    }
} // namespace star::resources
