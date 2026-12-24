#pragma once

#include <string>
#include <vector>

#include "../core/preferences.hpp"
#include "popups.hpp"
#include "star/ui/model.hpp"

namespace star::editor {
    class EditorWindow;

    class TopBar {
      public:
        TopBar(ui::Model& model, EditorWindow& editor, Popups& popups, Preferences& preferences,
               std::vector<platform::Menu> menus);

        void update(f32 delta_time);
        void set_task(std::string task);
        void on_find(std::function<void()> find);
        [[nodiscard]] bool run_shortcut(const platform::KeyEvent& event) const;
        [[nodiscard]] static bool is_drag_area(const Rml::Element* element);

      private:
        struct Title {
            std::string title;
            bool is_application{false};
            bool is_open{false};

            bool operator==(const Title&) const = default;

            static void describe(auto&& member) {
                member("title", &Title::title);
                member("is_application", &Title::is_application);
                member("is_open", &Title::is_open);
            }
        };

        void open(int menu, Rml::Element& button);
        void mark_open(int menu);
        void measure(f32 delta_time);
        void choose_players(const Vector2& at);

        EditorWindow& m_editor;
        Popups& m_popups;
        Preferences& m_preferences;
        std::vector<platform::Menu> m_menus;
        std::function<void()> m_find;
        int m_open_menu{-1};
        f32 m_time{0.0f};
        u32 m_frames{0};

        ui::Value<std::vector<Title>> m_titles;
        ui::Value<std::string> m_project;
        ui::Value<std::string> m_scene;
        ui::Value<bool> m_is_edited{false};
        ui::Value<std::string> m_state;
        ui::Value<int> m_players{1};
        ui::Value<bool> m_has_server{false};
        ui::Value<std::string> m_rate;
        ui::Value<std::string> m_frame;
        ui::Value<std::string> m_pace;
        ui::Value<f32> m_buttons_width{0.0f};
        ui::Value<bool> m_has_own_buttons{false};
        ui::Value<bool> m_is_maximized{false};
        ui::Value<std::string> m_path;
        ui::Value<std::string> m_task;
        ui::Value<std::string> m_find_keys;
    };
} // namespace star::editor
