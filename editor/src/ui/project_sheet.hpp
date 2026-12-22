#pragma once

#include <string>
#include <vector>

#include "star/ui/model.hpp"

namespace star::editor {
    class EditorWindow;
    class Popups;

    class ProjectSheet {
      public:
        ProjectSheet(ui::Model& model, EditorWindow& editor, Popups& popups);

        void open();
        void update();
        void set_folder(const std::filesystem::path& folder);

      private:
        struct Recent {
            std::string name;
            std::string where;

            bool operator==(const Recent&) const = default;

            static void describe(auto&& member) {
                member("name", &Recent::name);
                member("where", &Recent::where);
            }
        };

        void finish(bool succeeded);

        EditorWindow& m_editor;
        Popups& m_popups;
        ui::Value<std::string> m_name;
        ui::Value<std::string> m_folder;
        ui::Value<std::vector<Recent>> m_recent;
        bool m_is_open{false};
    };
} // namespace star::editor
