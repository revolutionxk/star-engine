#include "settings_window.hpp"

#include <RmlUi/Core/ElementDocument.h>

#include "../core/preferences.hpp"
#include "star/core/logger.hpp"
#include "star/ui/canvas.hpp"
#include "themes.hpp"

namespace star::editor {
    SettingsWindow::SettingsWindow(ui::Ui& ui, Preferences& preferences)
        : m_window(ui, "settings",
                   {.title = "Settings", .video_mode = {.size = {560.0f, 470.0f}, .resizable = false}}) {
        std::vector<Theme> themes;
        for (const auto& [id, label] : THEMES)
            themes.push_back({id, label});
        m_themes = std::move(themes);

        auto& model = canvas().create_model("settings");
        model.show("preferences", preferences);
        model.show("themes", m_themes);

        const auto document = canvas().open("editor/settings.rml");
        if (document)
            (*document)->Show();
        else
            STAR_LOG_ERROR(LogCategory::Editor, "{}", describe(document.error()));
    }
} // namespace star::editor
