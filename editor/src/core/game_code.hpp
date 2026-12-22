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
#include "star/scripting/script_host.hpp"

namespace star::project {
    class Project;
} // namespace star::project

namespace star::editor {
    class GameCode {
      public:
        GameCode(resources::ResourceManager& resources, Notifications& notifications)
            : m_resources(resources), m_notifications(notifications) {}

        void open(const project::Project& project, scene::Scene& scene);
        void update(f32 delta_time);
        void finish();

        using ReleaseBuild = std::function<std::expected<scripting::CompiledCode, std::string>()>;
        [[nodiscard]] ReleaseBuild release_build() const;

        [[nodiscard]] std::expected<std::filesystem::path, std::string> create_script(const std::string& name) const;
        [[nodiscard]] std::optional<reflection::TypeId> find_script(std::string_view name) const;

        [[nodiscard]] scripting::ScriptHost* scripts() const noexcept {
            return m_scripts.get();
        }

        [[nodiscard]] u32 revision() const noexcept {
            return m_revision;
        }

        [[nodiscard]] bool is_building() const noexcept {
            return m_build.valid();
        }

      private:
        using Files = std::map<std::filesystem::path, std::filesystem::file_time_type>;

        [[nodiscard]] Files find_files() const;
        [[nodiscard]] scripting::CodeSources sources() const;
        [[nodiscard]] bool start_scripts();
        void look();
        void build();
        void collect();
        void load(const scripting::CompiledCode& game);
        void report(const scripting::CompiledCode& game);

        resources::ResourceManager& m_resources;
        Notifications& m_notifications;
        std::unique_ptr<scripting::ScriptHost> m_scripts;
        std::future<scripting::CompiledCode> m_build;

        scene::Scene* m_scene{nullptr};
        std::filesystem::path m_root;
        std::string m_name;
        Files m_files;
        u64 m_problem{0};
        u32 m_revision{0};
        f32 m_waited{0.0f};
        bool m_can_start{true};
        bool m_has_loaded{false};
    };
} // namespace star::editor
