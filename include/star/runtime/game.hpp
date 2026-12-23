#pragma once

#include <chrono>
#include <filesystem>
#include <memory>
#include <string>
#include <string_view>

#include "star/core/result.hpp"
#include "star/core/types.hpp"
#include "star/resources/pack/asset_pack.hpp"
#include "star/resources/source/asset_source.hpp"
#include "star/runtime/game_manifest.hpp"
#include "star/runtime/simulation.hpp"
#include "star/scene/scene_loading.hpp"
#include "star/scripting/script_host.hpp"

namespace star::runtime {
    enum class GameError : u8 {
        SceneFailed,
        ScriptsFailed,
    };

    [[nodiscard]] std::string_view describe(GameError error);

    class Game {
      public:
        [[nodiscard]] static Result<Game, resources::PackError> open(const std::filesystem::path& pack_file);

        [[nodiscard]] const std::string& title() const noexcept {
            return m_manifest.title;
        }

        [[nodiscard]] const project::GameSettings& settings() const noexcept {
            return m_manifest.settings;
        }

        [[nodiscard]] Result<void, GameError> load(scene::Scene& scene, resources::ResourceManager& resources,
                                                   const scripting::ScriptFolders& folders);
        [[nodiscard]] Result<bool, GameError> continue_loading(std::chrono::microseconds budget);
        [[nodiscard]] f32 loading_progress() const;
        void start();
        void stop();

        [[nodiscard]] Simulation& simulation() const noexcept {
            return *m_simulation;
        }

      private:
        Game(GameManifest manifest, std::unique_ptr<resources::AssetSource> source);

        [[nodiscard]] Result<void, scripting::ScriptError> load_scripts(scene::Scene& scene,
                                                                        resources::ResourceManager& resources,
                                                                        const scripting::ScriptFolders& folders);

        GameManifest m_manifest;
        std::unique_ptr<resources::AssetSource> m_source;
        std::unique_ptr<scripting::ScriptHost> m_scripts;
        std::unique_ptr<Simulation> m_simulation;
        std::unique_ptr<scene::SceneLoading> m_loading;
        scene::Scene* m_scene{nullptr};
        resources::ResourceManager* m_resources{nullptr};
    };
} // namespace star::runtime
