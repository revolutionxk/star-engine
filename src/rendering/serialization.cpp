#include <optional>
#include <string>
#include <variant>

#include "star/core/logger.hpp"
#include "star/ecs/asset_fields.hpp"
#include "star/rendering/components/decal.hpp"
#include "star/rendering/components/image_zone.hpp"
#include "star/rendering/components/material_instance.hpp"
#include "star/rendering/components/mesh_renderer.hpp"
#include "star/rendering/components/particles.hpp"
#include "star/rendering/render_settings.hpp"
#include "star/resources/material_asset.hpp"
#include "star/resources/resource_manager.hpp"

namespace star::rendering {
    constexpr Vector4 MISSING_COLOR{1.0f, 0.0f, 1.0f, 1.0f};

    static void read_material(const nlohmann::json& j, Handle<resources::Material>& handle, ecs::ReadContext& context) {
        ecs::read_asset(j, "material", handle, context,
                        [&](const resources::AssetId& id) { return context.resources.load_material(id); },
                        {.albedo_color = MISSING_COLOR});
    }

    static void read_table(const nlohmann::json& j, Handle<resources::Texture>& handle, ecs::ReadContext& context) {
        ecs::read_asset(j, "color_table", handle, context, [&](const resources::AssetId& id) {
            return context.resources.load_texture(id, resources::TextureUse::Table);
        });
    }

    static std::optional<nlohmann::json> write_property(const MaterialProperty& property) {
        nlohmann::json j;
        j["name"] = property.name;
        j["stage"] = property.texture_stage;

        const auto write = [&j](const char* type, const auto& value) {
            j["type"] = type;
            j["value"] = value;
        };

        if (const auto* number = std::get_if<f32>(&property.value))
            write("Float", *number);
        else if (const auto* vec2 = std::get_if<Vector2>(&property.value))
            write("Vector2", *vec2);
        else if (const auto* vec3 = std::get_if<Vector3>(&property.value))
            write("Vector3", *vec3);
        else if (const auto* vec4 = std::get_if<Vector4>(&property.value))
            write("Vector4", *vec4);
        else if (const auto* matrix = std::get_if<Matrix4>(&property.value))
            write("Matrix4", matrix->m);
        else
            return std::nullopt;
        return j;
    }

    static std::optional<MaterialProperty::Value> read_value(const std::string& type, const nlohmann::json& j) {
        if (type == "Float")
            return j.get<f32>();
        if (type == "Vector2")
            return j.get<Vector2>();
        if (type == "Vector3")
            return j.get<Vector3>();
        if (type == "Vector4")
            return j.get<Vector4>();
        if (type == "Matrix4") {
            Matrix4 matrix;
            j.get_to(matrix.m);
            return matrix;
        }
        return std::nullopt;
    }

    static void read_property(const nlohmann::json& j, std::vector<MaterialProperty>& properties,
                              ecs::ReadContext& context) {
        const auto name = j.value("name", std::string{});
        try {
            const auto type = j.at("type").get<std::string>();
            if (auto value = read_value(type, j.at("value")))
                properties.push_back({name, std::move(*value), j.value("stage", u8{0})});
            else
                context.report("the parameter '" + name + "' has an unknown type, " + type);
        } catch (const nlohmann::json::exception& error) {
            context.report("the parameter '" + name + "' was ignored, " + error.what());
        }
    }
} // namespace star::rendering

namespace star::components {
    nlohmann::json to_json(const MeshRenderer& value, const ecs::WriteContext& context) {
        auto j = ecs::to_json(value, context);
        j["mesh"] = context.resources.id_of(value.mesh);
        j["material"] = context.resources.id_of(value.material);
        return j;
    }

    void from_json(const nlohmann::json& j, MeshRenderer& value, ecs::ReadContext& context) {
        ecs::from_json(j, value, context);
        ecs::read_asset(j, "mesh", value.mesh, context,
                        [&](const resources::AssetId& id) { return context.resources.load_mesh(id); });
        rendering::read_material(j, value.material, context);
    }

    nlohmann::json to_json(const MaterialInstance& value, const ecs::WriteContext& context) {
        nlohmann::json j;
        j["material"] = context.resources.id_of(value.material);
        auto& parameters = j["parameters"] = nlohmann::json::array();
        for (const auto& property : value.parameters)
            if (auto entry = rendering::write_property(property))
                parameters.push_back(std::move(*entry));
            else
                STAR_LOG_WARN(LogCategory::Rendering, "The material parameter '{}' cannot be saved", property.name);
        return j;
    }

    void from_json(const nlohmann::json& j, MaterialInstance& value, ecs::ReadContext& context) {
        rendering::read_material(j, value.material, context);
        const auto parameters = j.find("parameters");
        if (parameters == j.end())
            return;
        value.parameters.clear();
        for (const auto& property : *parameters)
            rendering::read_property(property, value.parameters, context);
    }
} // namespace star::components

namespace star::rendering {
    static nlohmann::json write_effects(const std::vector<ImageEffect>& effects, const ecs::WriteContext& context) {
        auto json = nlohmann::json::array();
        for (const auto& [shader, inputs, enabled] : effects)
            json.push_back({{"shader", context.resources.id_of(shader)},
                            {"inputs", resources::inputs_to_json(inputs, context.resources)},
                            {"enabled", enabled}});
        return json;
    }

    static std::vector<ImageEffect> read_effects(const nlohmann::json& json, ecs::ReadContext& context) {
        std::vector<ImageEffect> effects;
        for (const auto& entry : json) {
            ImageEffect effect{.enabled = entry.value("enabled", true)};
            ecs::read_asset(entry, "shader", effect.shader, context,
                            [&](const resources::AssetId& id) { return context.resources.load_shader(id); });
            resources::read_inputs(entry.value("inputs", nlohmann::json::object()), effect.inputs, effect.shader,
                                   context.resources);
            effects.push_back(std::move(effect));
        }
        return effects;
    }

    nlohmann::json to_json(const RenderSettings& value, const ecs::WriteContext& context) {
        return {
            {"post", ecs::to_json(value.post, context)},
            {"effects", write_effects(value.post.effects, context)},
            {"shadows", ecs::to_json(value.shadows, context)},
            {"environment", context.resources.id_of(value.environment)},
            {"color_table", context.resources.id_of(value.post.color_table)},
            {"environment_intensity", value.environment_intensity},
        };
    }

    void from_json(const nlohmann::json& j, RenderSettings& value, ecs::ReadContext& context) {
        ecs::from_json(j.value("post", nlohmann::json::object()), value.post, context);
        value.post.effects = read_effects(j.value("effects", nlohmann::json::array()), context);
        ecs::from_json(j.value("shadows", nlohmann::json::object()), value.shadows, context);
        read_table(j, value.post.color_table, context);
        ecs::read_asset(j, "environment", value.environment, context, [&](const resources::AssetId& id) {
            return context.resources.load_texture(id, resources::TextureUse::Environment);
        });
        value.environment_intensity = j.value("environment_intensity", value.environment_intensity);
    }
} // namespace star::rendering

namespace star::components {
    nlohmann::json to_json(const ImageZone& value, const ecs::WriteContext& context) {
        auto j = ecs::to_json(value, context);
        if (value.color_table.is_valid())
            j["color_table"] = context.resources.id_of(value.color_table);
        return j;
    }

    void from_json(const nlohmann::json& j, ImageZone& value, ecs::ReadContext& context) {
        ecs::from_json(j, value, context);
        rendering::read_table(j, value.color_table, context);
    }

    nlohmann::json to_json(const Decal& value, const ecs::WriteContext& context) {
        auto j = ecs::to_json(value, context);
        if (value.material.is_valid())
            j["material"] = context.resources.id_of(value.material);
        return j;
    }

    void from_json(const nlohmann::json& j, Decal& value, ecs::ReadContext& context) {
        ecs::from_json(j, value, context);
        rendering::read_material(j, value.material, context);
    }

    nlohmann::json to_json(const Particles& value, const ecs::WriteContext& context) {
        auto j = ecs::to_json(value, context);
        if (value.texture.is_valid())
            j["texture"] = context.resources.id_of(value.texture);
        return j;
    }

    void from_json(const nlohmann::json& j, Particles& value, ecs::ReadContext& context) {
        ecs::from_json(j, value, context);
        ecs::read_asset(j, "texture", value.texture, context, [&](const auto& id) {
            return context.resources.load_texture(id, resources::TextureUse::Color);
        });
    }
} // namespace star::components
