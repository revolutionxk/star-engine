#include "editor_app.hpp"

#include <memory>

#include "editor_window.hpp"
#include "star/platform/system.hpp"

namespace star::editor {
    EditorApp::EditorApp(const CommandLineArgs& args)
        : Application(args, {.log_file = (platform::user_data_path("Star Engine") / "editor.log").string()}) {}

    bool EditorApp::on_initialize() {
        if (const auto* editor_window = create_window<EditorWindow>(); !editor_window) {
            STAR_LOG_ERROR(LogCategory::Application, "Failed to create editor window");
            return false;
        }

        STAR_LOG_INFO(LogCategory::Application, "Editor initialized successfully");
        return true;
    }

    void EditorApp::on_shutdown() {
        STAR_LOG_INFO(LogCategory::Application, "Editor shutting down");
    }
} // namespace star::editor
