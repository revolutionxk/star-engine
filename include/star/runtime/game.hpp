#pragma once

#include <filesystem>
#include <memory>
#include <string>

#include "star/core/result.hpp"
#include "star/core/types.hpp"
#include "star/physics/physics_system.hpp"
#include "star/resources/pack/asset_pack.hpp"
#include "star/resources/source/asset_source.hpp"
#include "star/runtime/game_manifest.hpp"
#include "star/scene/scene_serializer.hpp"

namespace star::resources {
    class ResourceManager;
} // namespace star::resources

namespace star::scene {
    class Scene;
} // namespace star::scene

namespace star::runtime {
    class Game {
      public:
        [[nodiscard]] static Result<Game, resources::PackError> open(const std::filesystem::path& pack_file);

        [[nodiscard]] const std::string& title() const noexcept {
            return m_manifest.title;
        }

        [[nodiscard]] u32 physics_rate() const noexcept {
            return m_manifest.physics_rate;
        }

        [[nodiscard]] Result<scene::SceneReport, scene::SceneError> start(scene::Scene& scene,
                                                                          resources::ResourceManager& resources);
        void step(scene::Scene& scene, f32 fixed_dt);

      private:
        Game(GameManifest manifest, std::unique_ptr<resources::AssetSource> source);

        GameManifest m_manifest;
        std::unique_ptr<resources::AssetSource> m_source;
        std::unique_ptr<physics::PhysicsSystem> m_physics;
    };
} // namespace star::runtime
