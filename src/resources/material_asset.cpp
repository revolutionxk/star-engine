#include "star/resources/material_asset.hpp"

#include <array>

#include "star/core/logger.hpp"
#include "star/math/math.hpp"
#include "star/resources/material/material.hpp"
#include "star/resources/raw_assets.hpp"
#include "star/resources/resource_manager.hpp"

namespace star::resources {
    namespace detail {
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
            TextureSlot{"emissive_texture", &Material::emissive_texture, &RawMaterial::emissive_texture,
                        TextureUse::Color},
        };

        const nlohmann::json& body_of(const nlohmann::json& document) {
            return document.contains(MATERIAL_KEY) ? document[MATERIAL_KEY] : document;
        }

        nlohmann::json to_json(const Vector4& v) {
            return {{"x", v.x}, {"y", v.y}, {"z", v.z}, {"w", v.w}};
        }

        Vector4 vec4_or(const nlohmann::json& j, Vector4 fallback) {
            if (j.is_object()) {
                fallback.x = j.value("x", fallback.x);
                fallback.y = j.value("y", fallback.y);
                fallback.z = j.value("z", fallback.z);
                fallback.w = j.value("w", fallback.w);
            }
            return fallback;
        }
    } // namespace detail

    std::vector<TextureReference> material_textures(const nlohmann::json& document) {
        const nlohmann::json& body = detail::body_of(document);
        std::vector<TextureReference> textures;
        for (const auto& slot : detail::TEXTURE_SLOTS)
            if (auto name = body.value(slot.key, std::string{}); !name.empty())
                textures.push_back({std::move(name), slot.use});
        return textures;
    }

    nlohmann::json material_to_json(const Material& material, const ResourceManager& resources) {
        nlohmann::json body;
        body["shader"] = resources.id_of(material.shader).name;
        body["albedo_color"] = detail::to_json(material.albedo_color);
        body["emissive_color"] = detail::to_json(material.emissive_color);
        body["metallic"] = material.metallic;
        body["roughness"] = material.roughness;
        for (const auto& slot : detail::TEXTURE_SLOTS)
            body[slot.key] = resources.id_of(material.*slot.texture).name;
        return {{detail::MATERIAL_KEY, std::move(body)}};
    }

    nlohmann::json material_to_json(const RawMaterial& material, const RawModel& model) {
        nlohmann::json body;
        body["albedo_color"] = detail::to_json(material.albedo_color);
        body["emissive_color"] = detail::to_json(material.emissive_color);
        body["metallic"] = material.metallic;
        body["roughness"] = material.roughness;
        for (const auto& slot : detail::TEXTURE_SLOTS) {
            const i32 index = material.*slot.raw_texture;
            body[slot.key] = index >= 0 ? model.textures[static_cast<std::size_t>(index)].name : std::string{};
        }
        return {{detail::MATERIAL_KEY, std::move(body)}};
    }

    Material material_from_json(const nlohmann::json& document, ResourceManager& resources) {
        const nlohmann::json& body = detail::body_of(document);

        Material material;
        const auto shader = resources.find<Shader>(body.value("shader", std::string{}));
        material.shader = shader.is_valid() ? shader : resources.default_shader();
        material.albedo_color = detail::vec4_or(body.value("albedo_color", nlohmann::json{}), material.albedo_color);
        material.emissive_color =
            detail::vec4_or(body.value("emissive_color", nlohmann::json{}), material.emissive_color);
        material.metallic = body.value("metallic", material.metallic);
        material.roughness = body.value("roughness", material.roughness);

        for (const auto& slot : detail::TEXTURE_SLOTS) {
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
