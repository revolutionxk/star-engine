#include "star/runtime/game.hpp"

#include "star/core/common.hpp"
#include "star/resources/pack/asset_codec.hpp"
#include "star/resources/resource_manager.hpp"
#include "star/resources/source/pack_asset_source.hpp"
#include "star/scene/scene.hpp"
#include "star/scene/scene_serializer.hpp"

namespace star::runtime {
    std::expected<Game, resources::PackError> Game::open(const std::filesystem::path& pack_file) {
        auto pack = resources::AssetPack::open(pack_file);
        if (!pack)
            return std::unexpected(pack.error());

        const auto* entry = pack->find(resources::AssetKind::Project, MANIFEST_NAME);
        if (!entry)
            return std::unexpected(resources::PackError::Corrupt);
        const auto bytes = pack->read(*entry);
        if (!bytes)
            return std::unexpected(bytes.error());

        const auto document = resources::decode_document(*bytes);
        auto manifest = document ? read_manifest(*document) : std::nullopt;
        if (!manifest)
            return std::unexpected(resources::PackError::Corrupt);
        return Game{std::move(*manifest), std::make_unique<resources::PackAssetSource>(std::move(*pack))};
    }

    Game::Game(GameManifest manifest, std::unique_ptr<resources::AssetSource> source)
        : m_manifest(std::move(manifest)), m_source(std::move(source)) {}

    bool Game::start(scene::Scene& scene, resources::ResourceManager& resources) {
        const auto document = m_source->load_document(resources::AssetKind::Scene, m_manifest.default_scene);
        if (!document) {
            STAR_LOG_ERROR(LogCategory::Game, "The first scene '{}' is not in the game files",
                           m_manifest.default_scene);
            return false;
        }

        resources.set_asset_source(std::move(m_source));
        scene::load_scene(scene, *document);
        m_physics = std::make_unique<physics::PhysicsSystem>();
        return true;
    }

    void Game::step(scene::Scene& scene, const f32 fixed_dt) {
        m_physics->update(scene.world(), fixed_dt);
    }
} // namespace star::runtime
