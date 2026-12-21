#include <optional>
#include <stdexcept>
#include <string>
#include <variant>

#include "star/core/logger.hpp"
#include "star/core/reflection/reflect.hpp"
#include "star/core/uuid.hpp"
#include "star/ecs/serialization.hpp"
#include "star/rendering/components/material_instance.hpp"
#include "star/rendering/components/mesh_renderer.hpp"
#include "star/resources/resource_manager.hpp"
#include "star/resources/resource_resolver.hpp"

namespace star::components::detail {
    void write_asset(nlohmann::json& j, const std::string& key, const resources::AssetId& asset) {
        j[key] = asset.name;
        if (asset.uuid.is_valid())
            j[key + "Uuid"] = asset.uuid.to_string();
    }

    resources::AssetId read_asset(const nlohmann::json& j, const std::string& key) {
        return {UUID::parse(j.value(key + "Uuid", std::string{})).value_or(UUID{}), j.value(key, std::string{})};
    }

    std::optional<nlohmann::json> write_property(const rendering::MaterialProperty& property) {
        nlohmann::json j;
        j["Name"] = property.name;
        j["Stage"] = property.texture_stage;

        const auto write = [&j](const char* type, const auto& value) {
            j["Type"] = type;
            j["Value"] = value;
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

    rendering::MaterialProperty::Value read_value(const std::string& type, const nlohmann::json& j) {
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
        throw std::invalid_argument("unknown type '" + type + "'");
    }
} // namespace star::components::detail

namespace star::components {
    nlohmann::json to_json(const MeshRenderer& value) {
        nlohmann::json j;
        reflection::for_each_field(value, ecs::JsonWriteVisitor{j});

        if (const auto* rm = resources::ResourceResolver::active()) {
            detail::write_asset(j, "Mesh", {rm->mesh_uuid(value.mesh), rm->mesh_name(value.mesh)});
            detail::write_asset(j, "Material", {rm->material_uuid(value.material), rm->material_name(value.material)});
        }
        return j;
    }

    void from_json(const nlohmann::json& j, MeshRenderer& value) {
        reflection::for_each_field(value, ecs::JsonReadVisitor{j});

        auto* rm = resources::ResourceResolver::active();
        if (!rm) {
            return;
        }

        value.mesh = rm->get_or_load_mesh(detail::read_asset(j, "Mesh"));
        value.material = rm->get_or_load_material(detail::read_asset(j, "Material"));
    }

    nlohmann::json to_json(const MaterialInstance& value) {
        nlohmann::json j;
        j["Parameters"] = nlohmann::json::array();
        for (const auto& property : value.parameters) {
            if (auto entry = detail::write_property(property))
                j["Parameters"].push_back(std::move(*entry));
            else
                STAR_LOG_WARN(LogCategory::Resources, "Material property '{}' cannot be saved", property.name);
        }

        if (const auto* rm = resources::ResourceResolver::active(); rm && value.material.is_valid()) {
            detail::write_asset(j, "Material", {rm->material_uuid(value.material), rm->material_name(value.material)});
        }
        return j;
    }

    void from_json(const nlohmann::json& j, MaterialInstance& value) {
        value.parameters.clear();
        for (const auto& property : j.value("Parameters", nlohmann::json::array())) {
            try {
                value.parameters.push_back({
                    .name = property.at("Name").get<std::string>(),
                    .value = detail::read_value(property.at("Type").get<std::string>(), property.at("Value")),
                    .texture_stage = property.value("Stage", u8{0}),
                });
            } catch (const std::exception& e) {
                STAR_LOG_WARN(LogCategory::Resources, "Skipped material property: {}", e.what());
            }
        }

        auto* rm = resources::ResourceResolver::active();
        if (!rm) {
            return;
        }

        value.material = rm->get_or_load_material(detail::read_asset(j, "Material"));
    }
} // namespace star::components
