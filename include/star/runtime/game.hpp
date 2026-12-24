#pragma once

#include <filesystem>
#include <memory>
#include <optional>
#include <string>

#include "star/core/result.hpp"
#include "star/core/types.hpp"
#include "star/resources/pack/asset_pack.hpp"
#include "star/resources/source/asset_source.hpp"
#include "star/runtime/game_manifest.hpp"
#include "star/runtime/simulation.hpp"
#include "star/scripting/script_host.hpp"

namespace star::runtime {
    class Game {
      public:
        [[nodiscard]] static Result<Game, resources::PackError> open(const FilePart& pack_file);
        [[nodiscard]] static std::optional<Game> open_project(const std::filesystem::path& project,
                                                              const std::filesystem::path& changes);

        [[nodiscard]] const std::string& title() const noexcept {
            return m_manifest.title;
        }

        [[nodiscard]] const project::GameSettings& settings() const noexcept {
            return m_manifest.settings;
        }

        [[nodiscard]] Result<void, scripting::ScriptError>
        start(scene::Scene& scene, resources::ResourceManager& resources, const scripting::ScriptFolders& folders);
        void stop();
        void follow_code(scene::Scene& scene, resources::ResourceManager& resources);

        [[nodiscard]] Simulation& simulation() const noexcept {
            return *m_simulation;
        }

      private:
        Game(GameManifest manifest, std::unique_ptr<resources::AssetSource> source);

        [[nodiscard]] static std::optional<scripting::CompiledCode>
        read_code(const resources::ResourceManager& resources);
        [[nodiscard]] Result<void, scripting::ScriptError> load_scripts(scene::Scene& scene,
                                                                        resources::ResourceManager& resources,
                                                                        const scripting::ScriptFolders& folders);

        GameManifest m_manifest;
        std::unique_ptr<resources::AssetSource> m_source;
        std::unique_ptr<scripting::ScriptHost> m_scripts;
        std::unique_ptr<Simulation> m_simulation;
        std::filesystem::path m_code_file;
        std::filesystem::file_time_type m_code_changed{};
    };
} // namespace star::runtime
