#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include "../ui/panel.hpp"
#include "star/math/math.hpp"
#include "star/ui/model.hpp"

namespace star::editor {
    class EditorWindow;
    class Popups;

    class ContentPanel final : public Panel {
      public:
        ContentPanel(EditorWindow& editor, Popups& popups)
            : Panel("Content", "folder-open", Region::Bottom), m_editor(editor), m_popups(popups) {}

        [[nodiscard]] std::string view() const override {
            return "content";
        }

        void show_in(ui::Model& model) override;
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

            bool operator==(const Item&) const = default;

            static void describe(auto&& member) {
                member("name", &Item::name);
                member("label", &Item::label);
                member("asset", &Item::asset);
                member("icon", &Item::icon);
                member("color", &Item::color);
                member("look", &Item::look);
                member("picture", &Item::picture);
            }
        };

        [[nodiscard]] std::vector<File> read_folder() const;
        [[nodiscard]] Item item_of(const File& file) const;
        void go_to(std::filesystem::path folder);
        void open(const File& file);
        void open_menu(const Vector2& at, const File& file);
        void discard(const File& file);

        EditorWindow& m_editor;
        Popups& m_popups;
        std::filesystem::path m_root;
        std::filesystem::path m_folder;
        std::vector<std::filesystem::path> m_trail;
        std::vector<File> m_files;
        std::string m_last_search;
        f32 m_since_read{0.0f};
        bool m_is_stale{true};

        ui::Value<std::string> m_search;
        ui::Value<std::string> m_hint;
        ui::Value<std::string> m_selected;
        ui::Value<std::vector<std::string>> m_crumbs;
        ui::Value<std::vector<Item>> m_items;
    };
} // namespace star::editor
