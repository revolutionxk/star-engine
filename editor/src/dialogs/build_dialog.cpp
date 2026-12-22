#include "build_dialog.hpp"

#include <imgui.h>

#include "../editor_window.hpp"
#include "star/platform/system.hpp"

namespace star::editor {
    constexpr const char* BUILD_POPUP = "Build Game";

    BuildDialog::BuildDialog(EditorWindow* editor_window)
        : m_editor_window(editor_window), m_players(platform::base_path() / "players") {
#if defined(STAR_PLATFORM_WINDOWS)
        m_system = publish::System::Windows;
#elif defined(STAR_PLATFORM_MACOS)
        m_system = publish::System::MacOS;
#endif
    }

    void BuildDialog::start() {
        const auto* project = m_editor_window->projects().active();
        if (!project || !m_editor_window->save_active_scene())
            return;

        m_result.reset();
        m_progress.asset.clear();
        m_progress.count = 0;
        m_task = std::async(std::launch::async, [this, game = *project, system = m_system] {
            return publish::export_game(game, system, m_players, [this](const std::string& asset) {
                const std::lock_guard lock{m_progress.mutex};
                m_progress.asset = asset;
                ++m_progress.count;
            });
        });
    }

    void BuildDialog::collect_result() {
        if (!m_task.valid() || m_task.wait_for(0s) != std::future_status::ready)
            return;

        try {
            m_result = m_task.get();
        } catch (const std::exception& e) {
            STAR_LOG_ERROR(LogCategory::Editor, "Building the game failed: {}", e.what());
            m_result = std::unexpected(publish::ExportError::WriteFailed);
        }

        if (*m_result)
            STAR_LOG_INFO(LogCategory::Editor, "Game built in '{}'", (*m_result)->location.string());
        else
            STAR_LOG_ERROR(LogCategory::Editor, "Game not built: {}", describe(m_result->error()));
    }

    void BuildDialog::render() {
        collect_result();

        if (m_open_requested) {
            m_open_requested = false;
            ImGui::OpenPopup(BUILD_POPUP);
        }

        ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
        ImGui::SetNextWindowSize(ImVec2(560.0f, 360.0f), ImGuiCond_Appearing);
        bool keep_open = true;
        if (!ImGui::BeginPopupModal(BUILD_POPUP, &keep_open, ImGuiWindowFlags_NoCollapse))
            return;

        const auto* project = m_editor_window->projects().active();
        if (!project) {
            ImGui::CloseCurrentPopup();
            ImGui::EndPopup();
            return;
        }

        const bool building = m_task.valid();
        ImGui::BeginDisabled(building);
        render_system_choice();
        ImGui::Text("Starts with: %s", project->default_scene().c_str());

        std::error_code ec;
        const bool has_player = std::filesystem::exists(publish::player_file(m_players, m_system), ec);
        ImGui::BeginDisabled(!has_player);
        if (ImGui::Button("Save and Build", ImVec2(140.0f, 0.0f)))
            start();
        ImGui::EndDisabled();
        ImGui::EndDisabled();
        if (!has_player)
            ImGui::TextWrapped("The %s player is not installed. Put it in %s", label(m_system).data(),
                               publish::player_file(m_players, m_system).string().c_str());

        ImGui::Separator();
        if (building)
            render_progress();
        else if (m_result)
            render_result();
        ImGui::EndPopup();
    }

    void BuildDialog::render_system_choice() {
        if (!ImGui::BeginCombo("System", label(m_system).data()))
            return;
        for (const auto system : publish::SYSTEMS)
            if (ImGui::Selectable(label(system).data(), system == m_system))
                m_system = system;
        ImGui::EndCombo();
    }

    void BuildDialog::render_progress() {
        const std::lock_guard lock{m_progress.mutex};
        ImGui::Text("Packing... %u assets", m_progress.count);
        ImGui::TextDisabled("%s", m_progress.asset.c_str());
    }

    void BuildDialog::render_result() const {
        if (!*m_result) {
            ImGui::TextWrapped("Not built: %s.", describe(m_result->error()).data());
            return;
        }

        const auto& [location, cook, is_signed] = **m_result;
        ImGui::TextWrapped("Built with %zu assets in %s", cook.asset_count, location.string().c_str());
        if (ImGui::Button("Show in Folder"))
            platform::show_folder(location.parent_path());
        if (!is_signed)
            ImGui::TextWrapped("The application is not signed. macOS refuses it after a download until it is signed "
                               "on a Mac.");
        if (cook.missing.empty())
            return;

        ImGui::TextWrapped("%zu assets used by the scene were not found:", cook.missing.size());
        for (const auto& name : cook.missing)
            ImGui::BulletText("%s", name.c_str());
    }
} // namespace star::editor
