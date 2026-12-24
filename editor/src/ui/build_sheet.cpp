#include "build_sheet.hpp"

#include <spdlog/fmt/fmt.h>

#include "../editor_window.hpp"
#include "popups.hpp"
#include "star/platform/system.hpp"
#include "star/publish/phone_simulator.hpp"

namespace star::editor {
    BuildSheet::BuildSheet(ui::Model& model, EditorWindow& editor, Popups& popups)
        : m_editor(editor), m_popups(popups), m_players(platform::base_path() / "players") {
        std::vector<std::string> systems;
        for (const auto system : publish::SYSTEMS) {
            if (system == publish::host_system())
                m_chosen = static_cast<int>(systems.size());
            systems.emplace_back(publish::label(system));
        }
        m_systems = std::move(systems);

        model.show("first_scene", m_first_scene);
        model.show("systems", m_systems);
        model.show("chosen", m_chosen);
        model.show("is_building", m_is_building);
        model.show("can_build", m_can_build);
        model.show("has_game", m_has_game);
        model.show("is_for_simulator", m_is_for_simulator);
        model.show("is_opening", m_is_opening);
        model.show("progress", m_progress_text);
        model.show("result", m_lines);
        model.on("choose", [this](const int system) {
            if (m_task.valid())
                return;
            m_chosen = system;
            m_result.reset();
        });
        model.on("close", [this] { m_popups.close_all(); });
        model.on("show_game", [this] { platform::show_file((*m_result)->location); });
        model.on("open_in_simulator", [this] { open_in_simulator(); });
        model.on("build", [this] {
            if (*m_can_build)
                start();
        });
    }

    publish::System BuildSheet::system() const {
        return publish::SYSTEMS[static_cast<std::size_t>(*m_chosen)];
    }

    bool BuildSheet::has_player() const {
        std::error_code ec;
        return std::filesystem::exists(publish::player_file(m_players, system()), ec);
    }

    void BuildSheet::open() {
        if (m_is_open)
            return;
        m_is_open = true;
        m_first_scene = m_editor.projects().active()->default_scene();
        show();
        m_popups.open_sheet("build", true, [this] { m_is_open = false; });
    }

    std::vector<BuildSheet::Line> BuildSheet::result_lines() const {
        if (m_task.valid())
            return {};
        if (!has_player())
            return {{fmt::format("The {} player is not installed. Put it in {}", publish::label(system()),
                                 publish::player_file(m_players, system()).string()),
                     true}};
        if (!m_result)
            return {};
        if (!*m_result)
            return {{"The game was not built. " + describe(m_result->error()), true}};

        const auto& game = **m_result;
        const auto place = m_editor.projects().active()->to_relative(game.location);
        std::vector<Line> lines{{fmt::format("Built with {} assets in {}", game.cook.asset_count, place.string())}};
        if (!game.is_signed)
            lines.push_back(
                {"The application is not signed. After a download, macOS refuses it until it is signed on a Mac."});
        for (const auto& name : game.cook.missing)
            lines.push_back({"Not found: " + name, true});
        return lines;
    }

    void BuildSheet::show() {
        m_is_building = m_task.valid();
        m_can_build = !m_task.valid() && has_player();
        m_has_game = m_result && *m_result;
        m_is_for_simulator = *m_has_game && system() == publish::System::IPhoneSimulator;
        m_is_opening = m_opening.valid();
        m_progress_text = status();
        m_lines = result_lines();
    }

    void BuildSheet::open_in_simulator() {
        if (!m_opening.valid())
            m_opening = std::async(std::launch::async, publish::open_in_simulator, **m_result);
    }

    void BuildSheet::start() {
        const auto* project = m_editor.projects().active();
        if (!project || !m_editor.save_scene())
            return;

        m_result.reset();
        m_packed = 0;
        m_task = std::async(std::launch::async,
                            [this, game = *project, system = system(), compile = m_editor.code().release_build()]
                            -> Result<publish::ExportedGame, publish::ExportError> {
                                const auto code = compile();
                                if (!code)
                                    return fail(publish::ExportError::CodeRejected, {}, code.error());
                                return publish::export_game(game, system, m_players, *code, [this](const std::string&) {
                                    const std::lock_guard lock{m_mutex};
                                    ++m_packed;
                                });
                            });
    }

    void BuildSheet::collect_result() {
        if (!m_task.valid() || m_task.wait_for(std::chrono::seconds{0}) != std::future_status::ready)
            return;

        try {
            m_result = m_task.get();
        } catch (const std::exception& e) {
            m_result = fail(publish::ExportError::WriteFailed, {}, e.what());
        }
        m_editor.window().request_attention();
        if (m_is_open)
            return;
        if (*m_result)
            m_editor.notifications().info("The game is ready in " + (*m_result)->location.string());
        else
            m_editor.notifications().error("The game was not built", describe(m_result->error()));
    }

    std::string BuildSheet::status() {
        if (!m_task.valid())
            return {};
        const std::lock_guard lock{m_mutex};
        return fmt::format("Building the game, {} assets packed", m_packed);
    }

    void BuildSheet::update() {
        collect_result();
        if (m_opening.valid() && m_opening.wait_for(std::chrono::seconds{0}) == std::future_status::ready &&
            !m_opening.get())
            m_editor.notifications().error("The game was not opened",
                                           "The simulator did not answer. It comes with Xcode");
        if (m_is_open)
            show();
    }
} // namespace star::editor
