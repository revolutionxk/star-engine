#include "guests.hpp"

#include <algorithm>
#include <utility>

#include <nlohmann/json.hpp>

#include "../editor_window.hpp"
#include "star/core/file.hpp"
#include "star/platform/system.hpp"
#include "star/project/project.hpp"
#include "star/publish/game_exporter.hpp"
#include "star/runtime/game_manifest.hpp"
#include "star/scene/scene_serializer.hpp"

namespace star::editor {
    constexpr const char* FOLDER = "Play";
    constexpr f32 SECONDS_BETWEEN_READS = 0.25f;

    Guests::~Guests() {
        stop();
    }

    std::filesystem::path Guests::folder() const {
        return m_editor.projects().active()->cache_dir() / FOLDER;
    }

    bool Guests::prepare(const std::filesystem::path& scene_file) {
        if (m_plan.is_empty())
            return false;
        const auto refuse = [this](const std::string& reason) {
            m_editor.notifications().error("The other players did not open", reason);
            return false;
        };
        if (scene_file.empty())
            return refuse("Save this scene once, so they know which one to open");

        const auto& project = *m_editor.projects().active();
        const auto scene = project.to_relative(scene_file);
        std::error_code ec;
        std::filesystem::remove_all(folder() / project::layout::ASSETS, ec);
        std::filesystem::create_directories((folder() / scene).parent_path(), ec);
        if (const auto saved = scene::save_scene(m_editor.scene(), folder() / scene, m_editor.resources()); !saved)
            return refuse(describe(saved.error()));
        const runtime::GameManifest manifest{
            .title = project.name(), .default_scene = scene.generic_string(), .settings = project.settings()};
        if (const auto error = write_file(folder() / runtime::MANIFEST_FILE, runtime::to_json(manifest).dump(2)))
            return refuse(error.message());
        m_code_revision = m_editor.code().revision();
        if (const auto error = m_editor.code().copy_to(folder()))
            return refuse(error.message());
        return true;
    }

    scripting::NetworkPart Guests::part_of_editor() const noexcept {
        using scripting::NetworkPart;
        if (m_plan.is_empty() || !m_plan.join)
            return NetworkPart::Own;
        return m_plan.has_server ? NetworkPart::Guest : NetworkPart::Host;
    }

    void Guests::open(const std::string& name, const std::vector<std::string>& options) {
        const auto player = publish::player_file(platform::base_path() / "players", publish::host_system());
        std::vector arguments{player.string(), "--project=" + m_editor.projects().active()->root().string(),
                              "--changes=" + folder().string()};
        arguments.insert(arguments.end(), options.begin(), options.end());
        const auto log = folder() / name / "player.log";
        std::error_code ec;
        std::filesystem::remove(log, ec);
        auto process = platform::Process::start(arguments);
        if (!process) {
            m_editor.notifications().error(name + " did not open", player.string());
            return;
        }
        m_running.push_back(std::move(*process));
        m_logs.emplace_back(name, log);
    }

    void Guests::start() {
        if (m_plan.has_server)
            open("Server", {"--server"});
        for (u32 guest = 0; guest < m_plan.count; ++guest) {
            const auto number = std::to_string(guest + 2);
            std::vector options{"--player=" + number};
            if (m_plan.join)
                options.emplace_back("--joins");
            open("Player " + number, options);
        }
    }

    void Guests::update(const f32 delta_time) {
        m_since_read += delta_time;
        if ((m_running.empty() && m_leaving.empty()) || m_since_read < SECONDS_BETWEEN_READS)
            return;
        m_since_read = 0.0f;
        std::ranges::for_each(m_logs, &LogTail::read);
        for (auto* guests : {&m_running, &m_leaving})
            std::erase_if(*guests, [](const platform::Process& guest) { return !guest.is_running(); });
        if (const u32 revision = m_editor.code().revision(); std::exchange(m_code_revision, revision) != revision)
            static_cast<void>(m_editor.code().copy_to(folder()));
    }

    void Guests::stop() {
        for (const auto& guest : m_running)
            guest.stop();
        std::ranges::move(m_running, std::back_inserter(m_leaving));
        m_running.clear();
        m_logs.clear();
    }
} // namespace star::editor
