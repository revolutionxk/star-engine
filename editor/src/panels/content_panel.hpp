#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include "../core/asset_files.hpp"
#include "../ui/panel.hpp"
#include "star/math/math.hpp"
#include "star/platform/menu.hpp"
#include "star/ui/model.hpp"

namespace star::editor {
    class EditorWindow;
    class Popups;
    class ScriptSheet;
    class Thumbnails;

    class ContentPanel final : public Panel {
      public:
        ContentPanel(EditorWindow& editor, Popups& popups, ScriptSheet& scripts, Thumbnails& thumbnails);

        [[nodiscard]] std::string view() const override {
            return "content";
        }

        void show_in(ui::Model& model) override;
        void attach(Rml::Element& root) override;
        bool press(platform::KeyCode key) override;
        void update(f32 delta_time) override;

      private:
        struct File {
            std::filesystem::path path;
            bool is_folder{false};
            std::filesystem::file_time_type changed{};

            bool operator==(const File&) const = default;
        };

        struct Item {
            std::string name;
            std::string label;
            std::string asset;
            std::string icon;
            std::string color;
            std::string look;
            std::string picture;
            std::string shot;

            bool operator==(const Item&) const = default;

            static void describe(auto&& member) {
                member("name", &Item::name);
                member("label", &Item::label);
                member("asset", &Item::asset);
                member("icon", &Item::icon);
                member("color", &Item::color);
                member("look", &Item::look);
                member("picture", &Item::picture);
                member("shot", &Item::shot);
            }
        };

        void show_actions(ui::Model& model);
        [[nodiscard]] std::vector<File> read_folder() const;
        [[nodiscard]] const File* selected_file() const;
        [[nodiscard]] Item item_of(const File& file) const;
        void go_to(std::filesystem::path folder);
        void open(const File& file);
        void open_menu(const Vector2& at, const File& file);
        void open_folder_menu(const Vector2& at);
        [[nodiscard]] std::vector<platform::MenuItem> create_items(const std::filesystem::path& folder);
        void create(NewFile kind, const std::filesystem::path& folder);
        void start_renaming(const std::filesystem::path& file);
        void show_asset(const std::string& asset);
        void place_name_input();
        void reveal_selected();
        void finish_renaming(bool keeps);
        void duplicate(const std::filesystem::path& file);
        void move(const std::filesystem::path& file, const std::filesystem::path& folder);
        void discard(const File& file);

        EditorWindow& m_editor;
        Popups& m_popups;
        ScriptSheet& m_scripts;
        Thumbnails& m_thumbnails;
        u32 m_seen_pictures{0};
        Rml::Element* m_element{nullptr};
        std::filesystem::path m_root;
        std::filesystem::path m_folder;
        std::filesystem::path m_renamed;
        std::vector<std::filesystem::path> m_trail;
        std::vector<File> m_files;
        std::string m_last_search;
        f32 m_since_read{0.0f};
        bool m_is_stale{true};
        bool m_waits_for_name{false};
        bool m_waits_to_reveal{false};

        ui::Value<std::string> m_search;
        ui::Value<std::string> m_hint;
        ui::Value<std::string> m_selected;
        ui::Value<bool> m_is_renaming;
        ui::Value<std::string> m_new_name;
        ui::Value<std::vector<std::string>> m_crumbs;
        ui::Value<std::vector<Item>> m_items;
    };
} // namespace star::editor
