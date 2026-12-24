#pragma once

#include <chrono>
#include <expected>
#include <filesystem>
#include <functional>
#include <future>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

#include "notifications.hpp"
#include "star/core/types.hpp"
#include "star/project/project.hpp"
#include "star/scripting/script_host.hpp"

namespace star::editor {
    class GameCode {
      public:
        GameCode(resources::ResourceManager& resources, Notifications& notifications)
            : m_resources(resources), m_notifications(notifications) {}

        void open(const project::Project& project, scene::Scene& scene);
        void update(f32 delta_time);
        [[nodiscard]] bool is_current();

        using ReleaseBuild = std::function<std::expected<scripting::CompiledCode, std::string>()>;
        [[nodiscard]] ReleaseBuild release_build() const;

        [[nodiscard]] std::expected<std::filesystem::path, std::string> create_script(const std::string& name) const;
        void edit(std::string_view script = {}) const;
        [[nodiscard]] std::error_code copy_to(const std::filesystem::path& folder) const;
        [[nodiscard]] std::optional<reflection::TypeId> find_script(std::string_view name) const;

        [[nodiscard]] scripting::ScriptHost* scripts() const noexcept {
            return m_scripts.get();
        }

        [[nodiscard]] u32 revision() const noexcept {
            return m_revision;
        }

        [[nodiscard]] bool is_compiling() const noexcept {
            return m_build.valid() && m_building != m_loaded;
        }

      private:
        using Times = std::map<std::filesystem::path, std::filesystem::file_time_type>;

        struct Files {
            Times code;
            Times styles;
        };

        [[nodiscard]] Files find_files() const;
        [[nodiscard]] scripting::CodeSources sources() const;
        [[nodiscard]] std::filesystem::path file_of(std::string_view script) const;
        [[nodiscard]] bool start_scripts();
        void write_project() const;
        void look();
        void build();
        void collect();
        bool load(const scripting::CompiledCode& game);
        void load_kept();
        [[nodiscard]] std::string signature() const;
        [[nodiscard]] std::filesystem::path kept_folder() const;
        void report(const scripting::CompiledCode& game);

        resources::ResourceManager& m_resources;
        Notifications& m_notifications;
        std::unique_ptr<scripting::ScriptHost> m_scripts;
        std::future<scripting::CompiledCode> m_build;

        scene::Scene* m_scene{nullptr};
        std::optional<project::Project> m_project;
        Files m_files;
        std::string m_building;
        std::string m_loaded;
        u64 m_problem{0};
        u32 m_revision{0};
        f32 m_waited{0.0f};
        bool m_can_start{true};
        bool m_has_loaded{false};
    };
} // namespace star::editor
