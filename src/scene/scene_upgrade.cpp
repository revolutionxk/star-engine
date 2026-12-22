#include <cctype>
#include <cmath>
#include <string>

#include "star/math/math.hpp"
#include "star/scene/scene_serializer.hpp"

namespace star::scene {
    namespace detail {
        std::string snake_case(const std::string& label) {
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

        nlohmann::json with_snake_case_keys(const nlohmann::json& object) {
            if (!object.is_object())
                return object;
            auto renamed = nlohmann::json::object();
            for (const auto& [label, value] : object.items())
                renamed[snake_case(label)] = value;
            return renamed;
        }

        void join_asset_reference(nlohmann::json& fields, const std::string& key) {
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

        nlohmann::json upgraded_component(const nlohmann::json& component) {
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

        void upgrade_entity(nlohmann::json& entity) {
            if (!entity.is_object())
                return;
            if (const auto components = entity.find("components"); components != entity.end())
                for (auto& component : *components)
                    component = upgraded_component(component);
            if (const auto children = entity.find("children"); children != entity.end())
                for (auto& child : *children)
                    upgrade_entity(child);
        }

        void upgrade_labels_to_keys(nlohmann::json& document) {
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
        void visit_components(nlohmann::json& entities, const Visitor& visit) {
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

        nlohmann::json sun_entity(const nlohmann::json& atmosphere) {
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
                        {"direction",
                         {{"x", -std::cos(elevation) * std::sin(azimuth)},
                          {"y", -std::sin(elevation)},
                          {"z", -std::cos(elevation) * std::cos(azimuth)}}},
                        {"intensity", number("sun_intensity", 1.0f)},
                        {"shadows", true}}}}}};
        }

        void move_sun_to_light(nlohmann::json& document) {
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

        void turn_lights_with_transforms(nlohmann::json& document) {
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

                const auto axis = [&direction](const char* key) {
                    const auto value = direction.find(key);
                    return value != direction.end() && value->is_number() ? value->get<f32>() : 0.0f;
                };
                const Vector3 aim{axis("x"), axis("y"), axis("z")};
                const auto rotation = Quaternion::looking_along(aim.length() > 1e-3f ? aim : Vector3::down());
                components["Transform"]["rotation"] = {
                    {"x", rotation.x}, {"y", rotation.y}, {"z", rotation.z}, {"w", rotation.w}};
            });
        }
    } // namespace detail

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
        if (version < 1)
            detail::upgrade_labels_to_keys(document);
        if (version < 2)
            detail::move_sun_to_light(document);
        if (version < 3)
            detail::turn_lights_with_transforms(document);

        document["version"] = SCENE_VERSION;
        return document;
    }
} // namespace star::scene
