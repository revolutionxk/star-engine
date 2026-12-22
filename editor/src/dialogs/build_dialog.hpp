#pragma once

#include <future>
#include <mutex>
#include <optional>
#include <string>

#include "star/publish/game_exporter.hpp"

namespace star::editor {
    class EditorWindow;

    class BuildDialog {
      public:
        explicit BuildDialog(EditorWindow& editor);

        void open() {
            m_open_requested = true;
        }

        void render();

      private:
        using Export = Result<publish::ExportedGame, publish::ExportError>;

        struct Progress {
            std::mutex mutex;
            std::string asset;
            u32 count{0};
        };

        void start();
        void collect_result();
        void render_system_choice();
        void render_progress();
        void render_result() const;

        EditorWindow& m_editor;
        std::filesystem::path m_players;
        publish::System m_system{publish::System::Linux};
        bool m_open_requested{false};

        Progress m_progress;
        std::optional<Export> m_result;
        std::future<Export> m_task;
    };
} // namespace star::editor
