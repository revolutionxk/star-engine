#pragma once

#include <array>
#include <string>
#include <vector>

#include "../ui/panel.hpp"
#include "star/graphics/inventory.hpp"
#include "star/rendering/passes/preview_pass.hpp"
#include "star/ui/model.hpp"
#include "star/ui/rows.hpp"

namespace star::editor {
    class EditorWindow;

    class GpuPanel final : public Panel {
      public:
        explicit GpuPanel(EditorWindow& editor);

        [[nodiscard]] std::string view() const override {
            return "gpu";
        }

        void show_in(ui::Model& model) override;
        void update(f32 delta_time) override;

      private:
        enum class Category : u8 {
            Textures,
            Targets,
            Meshes,
            Shaders,
            Count
        };

        struct Item {
            Category category{Category::Textures};
            std::string key;
            graphics::ResourceRecord record;
            Handle<resources::Mesh> mesh{};
            u64 bytes{0};

            [[nodiscard]] bool has_picture() const;
        };

        struct Share {
            std::string name;
            std::string color;
            std::string size;
            int count{0};
            f32 part{0.0f};
            bool is_on{true};

            bool operator==(const Share&) const = default;

            static void describe(auto&& member) {
                member("name", &Share::name);
                member("color", &Share::color);
                member("size", &Share::size);
                member("count", &Share::count);
                member("part", &Share::part);
                member("is_on", &Share::is_on);
            }
        };

        struct Row {
            std::string key;
            std::string name;
            std::string path;
            std::string look;
            std::string size;
            std::string icon;
            std::string color;
            std::string tile;
            bool is_selected{false};

            bool operator==(const Row&) const = default;

            static void describe(auto&& member) {
                member("key", &Row::key);
                member("name", &Row::name);
                member("path", &Row::path);
                member("look", &Row::look);
                member("size", &Row::size);
                member("icon", &Row::icon);
                member("color", &Row::color);
                member("tile", &Row::tile);
                member("is_selected", &Row::is_selected);
            }
        };

        struct Figure {
            std::string name;
            std::string value;

            bool operator==(const Figure&) const = default;

            static void describe(auto&& member) {
                member("name", &Figure::name);
                member("value", &Figure::value);
            }
        };

        using Shares = std::array<u64, static_cast<std::size_t>(Category::Count)>;

        [[nodiscard]] static std::string look_of(const Item& item);

        void read();
        void show_shares();
        void show_items();
        void show_details();
        void draw_previews();
        void select(const std::string& key);
        [[nodiscard]] const Item* selected() const;
        [[nodiscard]] Row row_of(std::size_t index) const;
        [[nodiscard]] std::vector<Figure> figures_of(const Item& item) const;

        EditorWindow& m_editor;
        rendering::PreviewPass* m_previews{nullptr};

        std::vector<Item> m_items;
        std::vector<const Item*> m_shown;
        f32 m_since_read{1.0f};
        std::string m_searched;
        std::string m_selected;

        ui::Rows<Row> m_rows;
        ui::Value<std::string> m_search;
        ui::Value<std::string> m_total;
        ui::Value<std::vector<Share>> m_shares;
        ui::Value<std::string> m_name;
        ui::Value<std::vector<Figure>> m_figures;
        ui::Value<std::string> m_picture;
        ui::Value<f32> m_picture_width{0.0f};
        ui::Value<bool> m_has_channels{false};
        ui::Value<int> m_channel{0};
    };
} // namespace star::editor
