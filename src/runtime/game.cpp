#include "star/runtime/game.hpp"

#include "star/core/common.hpp"
#include "star/core/logger.hpp"
#include "star/resources/pack/asset_codec.hpp"
#include "star/resources/resource_manager.hpp"
#include "star/resources/source/pack_asset_source.hpp"
#include "star/scene/prefab_library.hpp"
#include "star/scene/scene.hpp"

namespace star::runtime {
    Result<Game, resources::PackError> Game::open(const std::filesystem::path& pack_file) {
        auto pack = resources::AssetPack::open(pack_file);
        if (!pack)
            return std::unexpected(pack.error());

        const auto* entry = pack->find(resources::AssetKind::Project, MANIFEST_NAME);
        if (!entry)
            return fail(resources::PackError::Corrupt, pack_file.string(), "the game manifest is missing");
        const auto bytes = pack->read(*entry);
        if (!bytes)
            return std::unexpected(bytes.error());

        const auto document = resources::decode_document(*bytes);
        auto manifest = document ? read_manifest(*document) : std::nullopt;
        if (!manifest)
            return fail(resources::PackError::Corrupt, pack_file.string(), "the game manifest is incomplete");
        return Game{std::move(*manifest), std::make_unique<resources::PackAssetSource>(std::move(*pack))};
    }

    std::string_view describe(const GameError error) {
        switch (error) {
            case GameError::SceneFailed:
                return "the first scene could not be opened";
            case GameError::ScriptsFailed:
                return "the scripts could not start";
        }
        return "unknown error";
    }

    Game::Game(GameManifest manifest, std::unique_ptr<resources::AssetSource> source)
        : m_manifest(std::move(manifest)), m_source(std::move(source)), m_simulation(std::make_unique<Simulation>()) {}

    Result<void, scripting::ScriptError> Game::load_scripts(scene::Scene& scene, resources::ResourceManager& resources,
                                                            const scripting::ScriptFolders& folders) {
        auto code = resources.read_file(CODE_FILE);
        if (!code)
            return {};
        auto scripts = scripting::ScriptHost::start(folders);
        if (!scripts)
            return std::unexpected(scripts.error());
        ecs::World* worlds[]{&scene.world(), &scene.prefabs().world()};
        const scripting::CompiledCode game{.code = std::move(*code),
                                           .symbols = resources.read_file(SYMBOLS_FILE).value_or(std::vector<u8>{})};
        if (const auto loaded = (*scripts)->load(game, worlds, resources); !loaded)
            return loaded;
        m_scripts = std::move(*scripts);
        return {};
    }

    Result<void, GameError> Game::load(scene::Scene& scene, resources::ResourceManager& resources,
                                       const scripting::ScriptFolders& folders) {
        m_scene = &scene;
        m_resources = &resources;
        resources.set_asset_source(std::move(m_source));
        if (const auto loaded = load_scripts(scene, resources, folders); !loaded)
            return fail(GameError::ScriptsFailed, {}, describe(loaded.error()));
        m_loading =
            std::make_unique<scene::SceneLoading>(resources, scene::asset_reader(resources, m_manifest.default_scene));
        return {};
    }

    Result<bool, GameError> Game::continue_loading(const std::chrono::microseconds budget) {
        m_loading->update(budget);
        if (!m_loading->is_ready())
            return false;
        const auto report = m_loading->take_document().and_then([this](nlohmann::json document) {
            return scene::deserialize_scene(*m_scene, std::move(document), *m_resources);
        });
        if (!report)
            return fail(GameError::SceneFailed, m_manifest.default_scene, describe(report.error()));
        for (const auto& problem : report->problems)
            STAR_LOG_WARN(LogCategory::Game, "{}", problem);
        return true;
    }

    f32 Game::loading_progress() const {
        return m_loading ? m_loading->progress().fraction() : 0.0f;
    }

    void Game::start() {
        m_loading.reset();
        m_simulation->use(m_manifest.settings);
        m_simulation->start(*m_scene, *m_resources, m_scripts.get());
    }

    void Game::stop() {
        m_loading.reset();
        m_simulation->stop();
        m_scripts.reset();
    }
} // namespace star::runtime
