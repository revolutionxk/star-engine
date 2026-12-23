#include <algorithm>
#include <cctype>
#include <cmath>
#include <string>
#include <utility>

#include "star/math/json.hpp"
#include "star/scene/prefab.hpp"
#include "star/scene/scene_serializer.hpp"

namespace star::scene {
    static std::string snake_case(const std::string& label) {
        std::string key;
        char previous = 0;
        for (const char c : label) {
            const auto byte = static_cast<unsigned char>(c);
            if (std::isalnum(byte)) {
                if (std::isupper(byte) && (std::islower(static_cast<unsigned char>(previous)) != 0 ||
                                           std::isdigit(static_cast<unsigned char>(previous)) != 0))
                    key += '_';
                key += static_cast<char>(std::tolower(byte));
            } else if (!key.empty() && key.back() != '_') {
                key += '_';
            }
            previous = c;
        }
        while (!key.empty() && key.back() == '_')
            key.pop_back();
        return key;
    }

    static nlohmann::json with_snake_case_keys(const nlohmann::json& object) {
        if (!object.is_object())
            return object;
        auto renamed = nlohmann::json::object();
        for (const auto& [label, value] : object.items())
            renamed[snake_case(label)] = value;
        return renamed;
    }

    static void join_asset_reference(nlohmann::json& fields, const std::string& key) {
        const std::string uuid_key = key + "_uuid";
        if (!fields.contains(key) && !fields.contains(uuid_key))
            return;

        auto reference = nlohmann::json::object();
        if (fields.contains(key))
            reference["name"] = std::move(fields[key]);
        if (fields.contains(uuid_key))
            reference["uuid"] = std::move(fields[uuid_key]);
        fields.erase(uuid_key);
        fields[key] = std::move(reference);
    }

    static nlohmann::json upgraded_component(const nlohmann::json& component) {
        auto fields = with_snake_case_keys(component);
        if (!fields.is_object())
            return fields;

        join_asset_reference(fields, "mesh");
        join_asset_reference(fields, "material");
        if (const auto parameters = fields.find("parameters"); parameters != fields.end())
            for (auto& parameter : *parameters)
                parameter = with_snake_case_keys(parameter);
        return fields;
    }

    static void upgrade_entity(nlohmann::json& entity) {
        if (!entity.is_object())
            return;
        if (const auto components = entity.find("components"); components != entity.end())
            for (auto& component : *components)
                component = upgraded_component(component);
        if (const auto children = entity.find("children"); children != entity.end())
            for (auto& child : *children)
                upgrade_entity(child);
    }

    static void upgrade_labels_to_keys(nlohmann::json& document) {
        if (const auto render = document.find("render"); render != document.end() && render->is_object()) {
            *render = with_snake_case_keys(*render);
            join_asset_reference(*render, "environment");
            for (const char* section : {"post", "shadows"})
                if (const auto it = render->find(section); it != render->end())
                    *it = with_snake_case_keys(*it);
        }
        if (const auto entities = document.find("entities"); entities != document.end())
            for (auto& entity : *entities)
                upgrade_entity(entity);
    }

    template<typename Visitor>
    static void visit_components(nlohmann::json& entities, const Visitor& visit) {
        for (auto& entity : entities) {
            if (!entity.is_object())
                continue;
            if (const auto components = entity.find("components");
                components != entity.end() && components->is_object())
                visit(*components);
            if (const auto children = entity.find("children"); children != entity.end())
                visit_components(*children, visit);
        }
    }

    static nlohmann::json sun_entity(const nlohmann::json& atmosphere) {
        const auto number = [&atmosphere](const char* key, const f32 fallback) {
            const auto value = atmosphere.find(key);
            return value != atmosphere.end() && value->is_number() ? value->get<f32>() : fallback;
        };
        const f32 elevation = number("sun_elevation", 0.4f);
        const f32 azimuth = number("sun_azimuth", 0.0f);
        return {{"name", "Sun"},
                {"components",
                 {{"Light",
                   {{"type", "Directional"},
                    {"direction", Vector3{-std::cos(elevation) * std::sin(azimuth), -std::sin(elevation),
                                          -std::cos(elevation) * std::cos(azimuth)}},
                    {"intensity", number("sun_intensity", 1.0f)},
                    {"shadows", true}}}}}};
    }

    static void move_sun_to_light(nlohmann::json& document) {
        const auto entities = document.find("entities");
        if (entities == document.end())
            return;

        bool has_directional = false;
        nlohmann::json sky;
        visit_components(*entities, [&](nlohmann::json& components) {
            if (const auto light = components.find("Light"); light != components.end() && light->is_object()) {
                const auto type = light->find("type");
                has_directional |= type == light->end() || *type == "Directional" || *type == 0;
            }
            if (const auto atmosphere = components.find("Atmosphere");
                atmosphere != components.end() && atmosphere->is_object()) {
                if (sky.is_null())
                    sky = *atmosphere;
                for (const char* key : {"sun_elevation", "sun_azimuth", "sun_intensity"})
                    atmosphere->erase(key);
            }
        });
        if (!has_directional && !sky.is_null())
            entities->push_back(sun_entity(sky));
    }

    static void turn_lights_with_transforms(nlohmann::json& document) {
        const auto entities = document.find("entities");
        if (entities == document.end())
            return;
        visit_components(*entities, [](nlohmann::json& components) {
            const auto light = components.find("Light");
            if (light == components.end() || !light->is_object() || !light->contains("direction"))
                return;
            const auto direction = std::move((*light)["direction"]);
            light->erase("direction");
            if (light->value("type", nlohmann::json{}) == "Point" || !direction.is_object())
                return;

            const auto aim = direction.get<Vector3>();
            components["Transform"]["rotation"] =
                Quaternion::looking_along(aim.length() > 1e-3f ? aim : Vector3::down());
        });
    }

    static nlohmann::json* object_in(nlohmann::json& node, const char* key) {
        const auto found = node.find(key);
        return found != node.end() && found->is_object() ? &*found : nullptr;
    }

    static void move_surface_to_collider(nlohmann::json& components, const bool is_whole) {
        auto* body = object_in(components, "RigidBody");
        if (!body || (is_whole && !components.contains("Collider")))
            return;
        for (const auto& [key, old_default] : {std::pair{"friction", 0.2f}, std::pair{"restitution", 0.0f}}) {
            if (const auto value = body->find(key); value != body->end())
                components["Collider"][key] = *value;
            else if (is_whole)
                components["Collider"][key] = old_default;
            body->erase(key);
        }
        if (!is_whole && body->empty())
            components.erase("RigidBody");
    }

    static void take_scale_out_of_collider(nlohmann::json& components, const Vector3& scale) {
        auto* collider = object_in(components, "Collider");
        if (!collider)
            return;
        const auto divided = [](const f32 size, const f32 by) { return size / std::max(std::abs(by), 1e-6f); };
        const auto shape = collider->find("shape");
        const bool is_known = shape != collider->end();
        const auto is = [&](const char* name, const int number) {
            return !is_known || *shape == name || *shape == number;
        };
        const f32 across = std::max(std::abs(scale.x), std::abs(scale.z));
        if (const auto half = collider->find("half_extents"); half != collider->end() && is("Box", 0)) {
            const auto size = half->get<Vector3>();
            *half = Vector3{divided(size.x, scale.x), divided(size.y, scale.y), divided(size.z, scale.z)};
        }
        if (const auto radius = collider->find("radius"); radius != collider->end())
            if (is("Sphere", 1) || is("Capsule", 2))
                *radius = divided(radius->get<f32>(), is("Capsule", 2) ? across : std::max(across, std::abs(scale.y)));
        if (const auto height = collider->find("half_height"); height != collider->end() && is("Capsule", 2))
            *height = divided(height->get<f32>(), scale.y);
    }

    static void let_colliders_follow_scale(nlohmann::json& node, const Vector3& scale_above, const bool is_whole) {
        if (!node.is_object())
            return;
        auto scale = scale_above;
        if (auto* components = object_in(node, "components")) {
            if (auto* transform = object_in(*components, "Transform"))
                scale = scale * transform->value("scale", Vector3{1.0f, 1.0f, 1.0f});
            move_surface_to_collider(*components, is_whole);
            take_scale_out_of_collider(*components, scale);
        }
        if (const auto children = node.find("children"); children != node.end())
            for (auto& child : *children)
                let_colliders_follow_scale(child, scale, is_whole);
        if (const auto added = node.find("added"); added != node.end())
            for (auto& child : *added)
                let_colliders_follow_scale(child, scale, true);
        if (const auto changes = node.find("changes"); changes != node.end())
            let_colliders_follow_scale(*changes, scale, false);
    }

    void upgrade_prefab(nlohmann::json& document) {
        if (document.value("version", 0u) < 2)
            let_colliders_follow_scale(document["prefab"], {1.0f, 1.0f, 1.0f}, true);
        document["version"] = PREFAB_VERSION;
    }

    Result<nlohmann::json, SceneError> upgrade_scene(nlohmann::json document) {
        if (!document.is_object())
            return fail(SceneError::Malformed);

        const auto version_field = document.find("version");
        const bool has_version = version_field != document.end();
        if (has_version && !version_field->is_number_unsigned())
            return fail(SceneError::Malformed, {}, "the version is not a number");

        const u64 version = has_version ? version_field->get<u64>() : 0;
        if (version > SCENE_VERSION)
            return fail(SceneError::NewerVersion, {}, "version " + std::to_string(version));
        try {
            if (version < 1)
                upgrade_labels_to_keys(document);
            if (version < 2)
                move_sun_to_light(document);
            if (version < 3)
                turn_lights_with_transforms(document);
            if (const auto entities = document.find("entities"); version < 4 && entities != document.end())
                for (auto& entity : *entities)
                    let_colliders_follow_scale(entity, {1.0f, 1.0f, 1.0f}, true);
        } catch (const nlohmann::json::exception& error) {
            return fail(SceneError::Malformed, {}, error.what());
        }

        document["version"] = SCENE_VERSION;
        return document;
    }
} // namespace star::scene
