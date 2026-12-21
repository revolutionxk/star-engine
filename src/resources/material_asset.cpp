#include "star/resources/material_asset.hpp"

#include <array>

#include "star/math/math.hpp"
#include "star/resources/material/material.hpp"
#include "star/resources/raw_assets.hpp"
#include "star/resources/resource_manager.hpp"

namespace star::resources {
    namespace detail {
        constexpr const char* MATERIAL_KEY = "star_material";

        struct TextureSlot {
            const char* key;
            graphics::ResourceHandle<Texture> Material::* texture;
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
        body["shader"] = resources.shader_name(material.shader);
        body["albedo_color"] = detail::to_json(material.albedo_color);
        body["emissive_color"] = detail::to_json(material.emissive_color);
        body["metallic"] = material.metallic;
        body["roughness"] = material.roughness;
        for (const auto& slot : detail::TEXTURE_SLOTS)
            body[slot.key] = resources.texture_name(material.*slot.texture);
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

    void material_from_json(const nlohmann::json& document, Material& material, ResourceManager& resources) {
        const nlohmann::json& body = detail::body_of(document);

        const auto shader = resources.shader_by_name(body.value("shader", std::string{}));
        material.shader = shader.is_valid() ? shader : resources.default_shader();

        if (body.contains("albedo_color"))
            material.albedo_color = detail::vec4_or(body["albedo_color"], material.albedo_color);
        if (body.contains("emissive_color"))
            material.emissive_color = detail::vec4_or(body["emissive_color"], material.emissive_color);
        material.metallic = body.value("metallic", material.metallic);
        material.roughness = body.value("roughness", material.roughness);

        for (const auto& slot : detail::TEXTURE_SLOTS)
            if (const auto name = body.value(slot.key, std::string{}); !name.empty())
                material.*slot.texture = resources.get_or_load_texture({.name = name}, slot.use);
    }
} // namespace star::resources
