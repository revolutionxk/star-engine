#include "star/runtime/game.hpp"

#include "star/core/common.hpp"
#include "star/resources/pack/asset_codec.hpp"
#include "star/resources/resource_manager.hpp"
#include "star/resources/source/pack_asset_source.hpp"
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

    Game::Game(GameManifest manifest, std::unique_ptr<resources::AssetSource> source)
        : m_manifest(std::move(manifest)), m_source(std::move(source)) {}

    Result<scene::SceneReport, scene::SceneError> Game::start(scene::Scene& scene,
                                                              resources::ResourceManager& resources) {
        auto document = m_source->load_document(resources::AssetKind::Scene, m_manifest.default_scene);
        if (!document)
            return fail(scene::SceneError::NotFound, m_manifest.default_scene,
                        std::string{describe(document.error().code)});

        resources.set_asset_source(std::move(m_source));
        m_physics = std::make_unique<physics::PhysicsSystem>();
        return scene::deserialize_scene(scene, std::move(*document), resources);
    }

    void Game::step(scene::Scene& scene, const f32 fixed_dt) {
        m_physics->update(scene.world(), fixed_dt);
    }
} // namespace star::runtime
