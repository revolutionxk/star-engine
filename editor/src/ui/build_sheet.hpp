#pragma once

#include <future>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

#include "star/publish/game_exporter.hpp"
#include "star/ui/model.hpp"

namespace star::editor {
    class EditorWindow;
    class Popups;

    class BuildSheet {
      public:
        BuildSheet(ui::Model& model, EditorWindow& editor, Popups& popups);

        void open();
        void update();

        [[nodiscard]] std::string status();

      private:
        using Export = Result<publish::ExportedGame, publish::ExportError>;

        struct Line {
            std::string text;
            bool is_problem{false};

            bool operator==(const Line&) const = default;

            static void describe(auto&& member) {
                member("text", &Line::text);
                member("is_problem", &Line::is_problem);
            }
        };

        void start();
        void collect_result();
        void show();
        [[nodiscard]] std::vector<Line> result_lines() const;
        [[nodiscard]] bool has_player() const;
        void open_in_simulator();
        [[nodiscard]] publish::System system() const;

        EditorWindow& m_editor;
        Popups& m_popups;
        std::filesystem::path m_players;
        bool m_is_open{false};

        ui::Value<std::string> m_first_scene;
        ui::Value<std::vector<std::string>> m_systems;
        ui::Value<int> m_chosen{0};
        ui::Value<bool> m_is_building{false};
        ui::Value<bool> m_can_build{false};
        ui::Value<bool> m_has_game{false};
        ui::Value<bool> m_is_for_simulator{false};
        ui::Value<bool> m_is_opening{false};
        ui::Value<std::string> m_progress_text;
        ui::Value<std::vector<Line>> m_lines;

        std::mutex m_mutex;
        u32 m_packed{0};
        std::optional<Export> m_result;
        std::future<Export> m_task;
        std::future<bool> m_opening;
    };
} // namespace star::editor
