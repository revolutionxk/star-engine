#pragma once

#include <string>
#include <vector>

#include "color_picker.hpp"
#include "popups.hpp"
#include "properties.hpp"
#include "star/ui/tool_window.hpp"

namespace star::editor {
    class EditorWindow;
    struct Preferences;

    class SettingsWindow {
      public:
        SettingsWindow(EditorWindow& editor, Preferences& preferences, PropertyInstancer& instancer,
                       const std::vector<platform::Menu>& menus);

        void update();
        void go_to(const std::string& page);

        [[nodiscard]] ui::Canvas& canvas() const noexcept {
            return m_window.canvas();
        }

        [[nodiscard]] bool is_open() const noexcept {
            return m_window.is_open();
        }

        void focus() const {
            m_window.window().focus();
        }

      private:
        struct Page {
            std::string id;
            std::string label;
            std::string icon;

            bool operator==(const Page&) const = default;

            static void describe(auto&& member) {
                member("id", &Page::id);
                member("label", &Page::label);
                member("icon", &Page::icon);
            }
        };

        struct Theme {
            std::string id;
            std::string label;

            bool operator==(const Theme&) const = default;

            static void describe(auto&& member) {
                member("id", &Theme::id);
                member("label", &Theme::label);
            }
        };

        struct Level {
            std::string label;
            std::string note;

            bool operator==(const Level&) const = default;

            static void describe(auto&& member) {
                member("label", &Level::label);
                member("note", &Level::note);
            }
        };

        struct Shortcut {
            std::string label;
            std::string keys;

            bool operator==(const Shortcut&) const = default;

            static void describe(auto&& member) {
                member("label", &Shortcut::label);
                member("keys", &Shortcut::keys);
            }
        };

        void show_in(ui::Model& model);
        void show_page();
        void add_interface();
        void add_scene_view();
        void add_graphics();
        void add_start();
        void add_project();
        void save_project() const;
        void collect_shortcuts(const std::vector<platform::MenuItem>& items);

        EditorWindow& m_editor;
        Preferences& m_preferences;
        ui::ToolWindow m_window;
        Popups m_popups;
        ColorPicker m_colors;
        PropertySheet m_sheet;
        std::string m_shown_page;
        std::string m_shown_search;

        ui::Value<std::vector<Page>> m_pages;
        ui::Value<std::string> m_page;
        ui::Value<std::string> m_title;
        ui::Value<std::string> m_query;
        ui::Value<std::vector<Theme>> m_themes;
        ui::Value<std::vector<Level>> m_levels;
        ui::Value<int> m_level{-1};
        ui::Value<std::vector<Shortcut>> m_shortcuts;
        ui::Value<std::string> m_version;
        ui::Value<std::string> m_graphics;
        ui::Value<f32> m_buttons_width{0.0f};
        ui::Value<bool> m_has_own_buttons{false};
    };
} // namespace star::editor
