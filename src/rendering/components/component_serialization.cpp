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
    void write_uuid(nlohmann::json& j, const char* key, const UUID& uuid) {
        if (uuid.is_valid()) {
            j[key] = uuid.to_string();
        }
    }

    UUID read_uuid(const nlohmann::json& j, const char* key) {
        if (!j.contains(key)) {
            return {};
        }
        const auto parsed = UUID::parse(j.value(key, std::string{}));
        return parsed.value_or(UUID{});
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
            j["Mesh"] = rm->mesh_name(value.mesh);
            j["Material"] = rm->material_name(value.material);
            detail::write_uuid(j, "MeshUuid", rm->mesh_uuid(value.mesh));
            detail::write_uuid(j, "MaterialUuid", rm->material_uuid(value.material));
        }
        return j;
    }

    void from_json(const nlohmann::json& j, MeshRenderer& value) {
        reflection::for_each_field(value, ecs::JsonReadVisitor{j});

        auto* rm = resources::ResourceResolver::active();
        if (!rm) {
            return;
        }

        if (const UUID mesh_uuid = detail::read_uuid(j, "MeshUuid"); mesh_uuid.is_valid()) {
            value.mesh = rm->mesh_by_uuid(mesh_uuid);
        }
        if (!value.mesh.is_valid() && j.contains("Mesh")) {
            value.mesh = rm->mesh_by_name(j.value("Mesh", std::string{}));
        }

        if (const UUID material_uuid = detail::read_uuid(j, "MaterialUuid"); material_uuid.is_valid()) {
            value.material = rm->material_by_uuid(material_uuid);
        }
        if (!value.material.is_valid() && j.contains("Material")) {
            value.material = rm->get_or_load_material(j.value("Material", std::string{}));
        }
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
            j["Material"] = rm->material_name(value.material);
            detail::write_uuid(j, "MaterialUuid", rm->material_uuid(value.material));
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

        if (const UUID uuid = detail::read_uuid(j, "MaterialUuid"); uuid.is_valid()) {
            value.material = rm->material_by_uuid(uuid);
        }
        if (!value.material.is_valid() && j.contains("Material")) {
            value.material = rm->get_or_load_material(j.value("Material", std::string{}));
        }
    }
} // namespace star::components
