#include "star/scene/scene_serializer.hpp"

#include "entity_tree.hpp"
#include "star/audio/components/sound_listener.hpp"
#include "star/core/json_file.hpp"
#include "star/ecs/components/camera.hpp"
#include "star/rendering/components/atmosphere.hpp"
#include "star/rendering/components/clouds.hpp"
#include "star/rendering/components/fog.hpp"
#include "star/rendering/components/light.hpp"
#include "star/resources/resource_manager.hpp"
#include "star/scene/prefab_library.hpp"
#include "star/scene/scene.hpp"

namespace star::scene {
    static void clear(const Scene& scene) {
        for (const auto& entity : scene.root().children())
            entity.destroy();
    }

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
            {"entities", TreeWriter{scene.prefabs(), resources}.children(scene.root())},
        };
    }

    Result<SceneReport, SceneError> deserialize_scene(Scene& scene, nlohmann::json document,
                                                      resources::ResourceManager& resources) {
        const auto upgraded = upgrade_scene(std::move(document));
        if (!upgraded)
            return std::unexpected(upgraded.error());

        clear(scene);
        scene.render_settings() = {};
        scene.prefabs().use(resources);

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
            TreeReader{scene.prefabs(), scene.world(), context}.children(*entities, scene.root());

        resources.release_asset_cache();
        return SceneReport{std::move(context.problems)};
    }

    static bool is_sun(const components::Light& light) {
        return light.type == components::Light::Type::Directional;
    }

    template<typename Visit>
    static void visit_below(const ecs::Entity& parent, const Visit& visit) {
        for (const auto& child : parent.children()) {
            visit(child);
            visit_below(child, visit);
        }
    }

    Result<SceneReport, SceneError> add_scene(Scene& scene, nlohmann::json document, const ecs::Entity& parent,
                                              resources::ResourceManager& resources) {
        const auto upgraded = upgrade_scene(std::move(document));
        if (!upgraded)
            return std::unexpected(upgraded.error());

        auto& world = scene.world();
        const bool has_camera = world.count<components::PrimaryCamera>() > 0;
        const bool has_sky = world.count<components::Atmosphere>() > 0;
        const bool has_fog = world.count<components::Fog>() > 0;
        const bool has_clouds = world.count<components::Clouds>() > 0;
        const bool has_listener = world.count<components::SoundListener>() > 0;
        bool has_sun = false;
        world.each<const components::Light>(
            [&](const ecs::Entity&, const components::Light& light) { has_sun |= is_sun(light); });

        ecs::ReadContext context{resources};
        if (const auto entities = upgraded->find("entities"); entities != upgraded->end())
            TreeReader{scene.prefabs(), world, context}.children(*entities, parent);
        visit_below(parent, [&](const ecs::Entity& entity) {
            if (has_camera)
                entity.remove<components::PrimaryCamera>();
            if (has_sky)
                entity.remove<components::Atmosphere>();
            if (has_fog)
                entity.remove<components::Fog>();
            if (has_clouds)
                entity.remove<components::Clouds>();
            if (has_listener)
                entity.remove<components::SoundListener>();
            if (const auto* light = entity.get<components::Light>(); has_sun && light && is_sun(*light))
                entity.remove<components::Light>();
        });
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

    static Result<nlohmann::json, SceneError> read_document(const std::filesystem::path& path) {
        return read_json(path).transform_error([&path](const Error<JsonError>& error) {
            const auto code = error == JsonError::Unreadable ? SceneError::NotFound : SceneError::Malformed;
            return Error<SceneError>{code, path.string(), error.detail};
        });
    }

    Result<nlohmann::json, SceneError> read_scene(const std::filesystem::path& path) {
        return read_document(path).and_then(upgrade_scene).transform_error([&path](Error<SceneError> error) {
            error.subject = path.string();
            return error;
        });
    }

    Result<nlohmann::json, SceneError> read_prefab(const std::filesystem::path& path) {
        return read_document(path).transform([](nlohmann::json document) {
            upgrade_prefab(document);
            return document;
        });
    }

    Result<SceneReport, SceneError> load_scene(Scene& scene, const std::filesystem::path& path,
                                               resources::ResourceManager& resources) {
        return read_scene(path).and_then(
            [&](nlohmann::json document) { return deserialize_scene(scene, std::move(document), resources); });
    }
} // namespace star::scene
