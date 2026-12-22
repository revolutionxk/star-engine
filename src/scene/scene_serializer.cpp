#include "star/scene/scene_serializer.hpp"

#include "star/core/json_file.hpp"
#include "star/ecs/component_registry.hpp"
#include "star/resources/resource_manager.hpp"
#include "star/scene/scene.hpp"

namespace star::scene {
    namespace detail {
        nlohmann::json serialize_children(const ecs::Entity& parent, const ecs::WriteContext& context) {
            auto nodes = nlohmann::json::array();
            for (const auto& entity : parent.children()) {
                nlohmann::json node{{"name", entity.name()},
                                    {"components", ecs::serialize_components(entity, context)}};
                if (auto children = serialize_children(entity, context); !children.empty())
                    node["children"] = std::move(children);
                nodes.push_back(std::move(node));
            }
            return nodes;
        }

        void deserialize_children(Scene& scene, const nlohmann::json& nodes, const ecs::Entity& parent,
                                  ecs::ReadContext& context) {
            if (!nodes.is_array()) {
                context.report("the list of entities is damaged and was left out");
                return;
            }

            for (const auto& node : nodes) {
                if (!node.is_object()) {
                    context.report("a damaged entity was left out");
                    continue;
                }

                const auto name = node.find("name");
                const auto entity = scene.create_entity(
                    name != node.end() && name->is_string() ? name->get<std::string>() : std::string{}, parent);
                context.place = std::string{entity.name()};
                if (const auto components = node.find("components"); components != node.end())
                    ecs::deserialize_components(entity, *components, context);
                if (const auto children = node.find("children"); children != node.end())
                    deserialize_children(scene, *children, entity, context);
            }
        }

        void clear(const Scene& scene) {
            for (const auto& entity : scene.root().children())
                entity.destroy();
        }
    } // namespace detail

    std::string_view describe(const SceneError error) {
        switch (error) {
            case SceneError::NotFound:
                return "the scene does not exist or cannot be opened";
            case SceneError::Malformed:
                return "the scene file is damaged";
            case SceneError::NewerVersion:
                return "the scene was saved by a newer version of the engine";
            case SceneError::WriteFailed:
                return "the scene could not be saved";
        }
        return "unknown error";
    }

    nlohmann::json serialize_scene(const Scene& scene, const resources::ResourceManager& resources) {
        const ecs::WriteContext context{resources};
        return {
            {"version", SCENE_VERSION},
            {"scene", scene.name()},
            {"render", to_json(scene.render_settings(), context)},
            {"entities", detail::serialize_children(scene.root(), context)},
        };
    }

    Result<SceneReport, SceneError> deserialize_scene(Scene& scene, nlohmann::json document,
                                                      resources::ResourceManager& resources) {
        const auto upgraded = upgrade_scene(std::move(document));
        if (!upgraded)
            return std::unexpected(upgraded.error());

        detail::clear(scene);
        scene.render_settings() = {};

        ecs::ReadContext context{resources};
        if (const auto render = upgraded->find("render"); render != upgraded->end()) {
            context.place = "render settings";
            try {
                from_json(*render, scene.render_settings(), context);
            } catch (const nlohmann::json::exception& error) {
                context.report(error.what());
            }
            context.place.clear();
        }
        if (const auto entities = upgraded->find("entities"); entities != upgraded->end())
            detail::deserialize_children(scene, *entities, scene.root(), context);

        resources.release_asset_cache();
        return SceneReport{std::move(context.problems)};
    }

    Result<void, SceneError> save_scene(const Scene& scene, const std::filesystem::path& path,
                                        const resources::ResourceManager& resources) {
        try {
            if (const auto error = write_file(path, serialize_scene(scene, resources).dump(2)))
                return fail(SceneError::WriteFailed, path.string(), error.message());
        } catch (const std::exception& error) {
            return fail(SceneError::WriteFailed, path.string(), error.what());
        }
        return {};
    }

    Result<SceneReport, SceneError> load_scene(Scene& scene, const std::filesystem::path& path,
                                               resources::ResourceManager& resources) {
        auto document = read_json(path);
        if (!document) {
            const auto code = document.error() == JsonError::Unreadable ? SceneError::NotFound : SceneError::Malformed;
            return fail(code, path.string(), document.error().detail);
        }

        auto report = deserialize_scene(scene, std::move(*document), resources);
        if (!report)
            report.error().subject = path.string();
        return report;
    }
} // namespace star::scene
