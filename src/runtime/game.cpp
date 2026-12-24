#include "star/runtime/game.hpp"

#include "star/core/common.hpp"
#include "star/core/json_file.hpp"
#include "star/resources/pack/asset_codec.hpp"
#include "star/resources/resource_manager.hpp"
#include "star/resources/source/pack_asset_source.hpp"
#include "star/resources/source/project_asset_source.hpp"
#include "star/scene/prefab_library.hpp"
#include "star/scene/scene.hpp"

namespace star::runtime {
    Result<Game, resources::PackError> Game::open(const FilePart& pack_file) {
        auto pack = resources::AssetPack::open(pack_file);
        if (!pack)
            return std::unexpected(pack.error());

        const auto* entry = pack->find(resources::AssetKind::Project, MANIFEST_NAME);
        if (!entry)
            return fail(resources::PackError::Corrupt, pack_file.path.string(), "the game manifest is missing");
        const auto bytes = pack->read(*entry);
        if (!bytes)
            return std::unexpected(bytes.error());

        const auto document = resources::decode_document(*bytes);
        auto manifest = document ? read_manifest(*document) : std::nullopt;
        if (!manifest)
            return fail(resources::PackError::Corrupt, pack_file.path.string(), "the game manifest is incomplete");
        return Game{std::move(*manifest), std::make_unique<resources::PackAssetSource>(std::move(*pack))};
    }

    std::optional<Game> Game::open_project(const std::filesystem::path& project, const std::filesystem::path& changes) {
        const auto document = read_json(changes / MANIFEST_FILE);
        auto manifest = document ? read_manifest(*document) : std::nullopt;
        if (!manifest)
            return std::nullopt;
        auto source = std::make_unique<resources::ProjectAssetSource>(project);
        source->read_first_from(changes);
        Game game{std::move(*manifest), std::move(source)};
        std::error_code ec;
        game.m_code_file = changes / CODE_FILE;
        game.m_code_changed = std::filesystem::last_write_time(game.m_code_file, ec);
        return game;
    }

    Game::Game(GameManifest manifest, std::unique_ptr<resources::AssetSource> source)
        : m_manifest(std::move(manifest)), m_source(std::move(source)), m_simulation(std::make_unique<Simulation>()) {}

    std::optional<scripting::CompiledCode> Game::read_code(const resources::ResourceManager& resources) {
        auto code = resources.read_file(CODE_FILE);
        if (!code)
            return std::nullopt;
        return scripting::CompiledCode{.code = std::move(*code),
                                       .symbols = resources.read_file(SYMBOLS_FILE).value_or(std::vector<u8>{})};
    }

    void Game::follow_code(scene::Scene& scene, resources::ResourceManager& resources) {
        std::error_code ec;
        const auto changed = std::filesystem::last_write_time(m_code_file, ec);
        if (!m_scripts || ec || changed == std::exchange(m_code_changed, changed))
            return;
        ecs::World* worlds[]{&scene.world(), &scene.prefabs().world()};
        const auto game = read_code(resources);
        const auto loaded = game ? m_scripts->load(*game, worlds, resources) : Result<void, scripting::ScriptError>{};
        if (!loaded)
            STAR_LOG_ERROR(LogCategory::Scripting, "The new code was not loaded. {}", describe(loaded.error()));
    }

    Result<void, scripting::ScriptError> Game::load_scripts(scene::Scene& scene, resources::ResourceManager& resources,
                                                            const scripting::ScriptFolders& folders) {
        const auto game = read_code(resources);
        if (!game)
            return {};
        auto scripts = scripting::ScriptHost::start(folders);
        if (!scripts)
            return std::unexpected(scripts.error());
        ecs::World* worlds[]{&scene.world(), &scene.prefabs().world()};
        if (const auto loaded = (*scripts)->load(*game, worlds, resources); !loaded)
            return loaded;
        m_scripts = std::move(*scripts);
        return {};
    }

    Result<void, scripting::ScriptError> Game::start(scene::Scene& scene, resources::ResourceManager& resources,
                                                     const scripting::ScriptFolders& folders) {
        resources.set_asset_source(std::move(m_source));
        return load_scripts(scene, resources, folders).transform([&] {
            m_simulation->use(m_manifest.settings);
            m_simulation->set_title(m_manifest.title);
            m_simulation->start(scene, resources, m_scripts.get(), m_manifest.default_scene);
        });
    }

    void Game::stop() {
        m_simulation->stop();
        m_scripts.reset();
    }
} // namespace star::runtime
