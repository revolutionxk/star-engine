#pragma once

#include <array>
#include <filesystem>
#include <string>
#include <string_view>

#include "star/core/result.hpp"
#include "star/core/types.hpp"
#include "star/project/game_settings.hpp"

namespace star::project {
    namespace layout {
        inline constexpr std::string_view PROJECT_EXTENSION = ".starproject";
        inline constexpr std::string_view SCENE_EXTENSION = ".starscene";
        inline constexpr std::string_view MATERIAL_EXTENSION = ".starmat";
        inline constexpr std::string_view SHADER_EXTENSION = ".starshader";
        inline constexpr std::string_view PREFAB_EXTENSION = ".starprefab";
        inline constexpr std::string_view GRAPH_EXTENSION = ".staranim";
        inline constexpr std::string_view SOUND_EXTENSION = ".starsound";
        inline constexpr std::string_view TERRAIN_EXTENSION = ".starterrain";
        inline constexpr std::string_view CODE_EXTENSION = ".cs";
        inline constexpr std::string_view SCREEN_EXTENSION = ".razor";
        inline constexpr std::array<std::string_view, 3> STYLE_EXTENSIONS{".rcss", ".scss", ".css"};
        inline constexpr std::string_view CODE = "Code";
        inline constexpr std::string_view ASSETS = "Assets";
        inline constexpr std::string_view SCENES = "Assets/Scenes";
        inline constexpr std::string_view MATERIALS = "Assets/Materials";
        inline constexpr std::string_view PREFABS = "Assets/Prefabs";
        inline constexpr std::string_view MODELS = "Assets/Models";
        inline constexpr std::string_view ANIMATIONS = "Assets/Animations";
        inline constexpr std::string_view SOUNDS = "Assets/Sounds";
        inline constexpr std::string_view TERRAINS = "Assets/Terrains";
        inline constexpr std::string_view TEXTURES = "Assets/Textures";
        inline constexpr std::string_view ENVIRONMENTS = "Assets/Environments";
        inline constexpr std::string_view UI = "Assets/UI";
        inline constexpr std::string_view CONFIG = "Config";
        inline constexpr std::string_view CACHE = "Cache";
        inline constexpr std::string_view BUILDS = "Builds";
    } // namespace layout

    enum class ProjectError : u8 {
        NameMissing,
        AlreadyExists,
        NotFound,
        Malformed,
        WriteFailed
    };

    [[nodiscard]] std::string_view describe(ProjectError error);

    [[nodiscard]] std::filesystem::path free_path(const std::filesystem::path& folder, const std::string& name,
                                                  std::string_view extension);

    [[nodiscard]] std::string scene_file(const std::string& name);

    class Project {
      public:
        [[nodiscard]] static Result<Project, ProjectError> create(const std::filesystem::path& parent_dir,
                                                                  std::string_view name);

        [[nodiscard]] static Result<Project, ProjectError> load(const std::filesystem::path& path);
        [[nodiscard]] Result<void, ProjectError> save() const;

        [[nodiscard]] const std::string& name() const {
            return m_name;
        }

        [[nodiscard]] const std::filesystem::path& root() const {
            return m_root;
        }

        [[nodiscard]] std::filesystem::path manifest_path() const;

        [[nodiscard]] std::filesystem::path code_dir() const {
            return m_root / layout::CODE;
        }

        [[nodiscard]] std::filesystem::path solution_path() const {
            return m_root / (m_name + ".sln");
        }

        [[nodiscard]] std::filesystem::path assets_dir() const {
            return m_root / layout::ASSETS;
        }

        [[nodiscard]] std::filesystem::path scenes_dir() const {
            return m_root / layout::SCENES;
        }

        [[nodiscard]] std::filesystem::path config_dir() const {
            return m_root / layout::CONFIG;
        }

        [[nodiscard]] std::filesystem::path cache_dir() const {
            return m_root / layout::CACHE;
        }

        [[nodiscard]] std::filesystem::path resolve(const std::filesystem::path& relative) const;
        [[nodiscard]] std::filesystem::path to_relative(const std::filesystem::path& absolute) const;

        [[nodiscard]] std::filesystem::path new_scene_path(const std::string& name) const;

        [[nodiscard]] const std::string& default_scene() const {
            return m_default_scene;
        }

        void set_default_scene(std::string relative_path) {
            m_default_scene = std::move(relative_path);
        }

        [[nodiscard]] const GameSettings& settings() const noexcept {
            return m_settings;
        }

        [[nodiscard]] GameSettings& settings() noexcept {
            return m_settings;
        }

      private:
        std::filesystem::path m_root;
        std::string m_name;
        std::string m_engine_version;
        std::string m_default_scene;
        GameSettings m_settings;
    };
} // namespace star::project
