#pragma once

#include <functional>
#include <string>
#include <vector>

#include "star/platform/menu.hpp"
#include "star/ui/model.hpp"

namespace star::ecs {
    class Entity;
} // namespace star::ecs

namespace star::editor {
    class EditorWindow;
    class Popups;

    class Palette {
      public:
        struct Candidate {
            std::string label;
            std::string where;
            std::string keys;
            std::string icon;
            std::string color;
            std::function<void()> action;
        };

        Palette(ui::Model& model, EditorWindow& editor, Popups& popups, std::vector<platform::Menu> menus);

        void open();
        void update();

      private:
        struct Answer {
            std::string label;
            std::string where;
            std::string keys;
            std::string icon;
            std::string color;

            bool operator==(const Answer&) const = default;

            static void describe(auto&& member) {
                member("label", &Answer::label);
                member("where", &Answer::where);
                member("keys", &Answer::keys);
                member("icon", &Answer::icon);
                member("color", &Answer::color);
            }
        };

        void add_items(const std::vector<platform::MenuItem>& items, const std::string& where);
        void add_entities(const ecs::Entity& parent);
        void add_files();
        void search();
        void press(int key);
        void run(int index);

        EditorWindow& m_editor;
        Popups& m_popups;
        std::vector<platform::Menu> m_menus;
        std::vector<Candidate> m_candidates;
        std::vector<std::size_t> m_found;
        std::string m_searched;
        bool m_is_open{false};

        ui::Value<std::string> m_query;
        ui::Value<int> m_chosen{0};
        ui::Value<std::vector<Answer>> m_answers;
    };
} // namespace star::editor
