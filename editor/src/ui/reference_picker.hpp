#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include "slot.hpp"
#include "star/ui/model.hpp"
#include "star/ui/rows.hpp"

namespace star::ecs {
    class Entity;
} // namespace star::ecs

namespace star::editor {
    class EditorWindow;
    class Popups;
    class Thumbnails;

    class ReferencePicker final : public SlotHelper {
      public:
        ReferencePicker(ui::Model& model, EditorWindow& editor, Popups& popups, Thumbnails& thumbnails);

        void open(const void* asker, const Vector2& at, const Slot& slot, const std::string& current) override;
        void open_menu(const void* asker, const Vector2& at, const Slot& slot, const std::string& current) override;
        void aim(const void* asker, const Slot& slot) override;
        void leave(const void* asker) override;
        void update();

        [[nodiscard]] bool is_aiming_for(const void* asker) const override;

      private:
        struct Candidate {
            std::string name;
            std::string label;
            std::string where;
            std::string icon;
            std::string color;
        };

        struct Row {
            std::string label;
            std::string where;
            std::string icon;
            std::string color;
            std::string picture;
            bool is_current{false};

            bool operator==(const Row&) const = default;

            static void describe(auto&& member) {
                member("label", &Row::label);
                member("where", &Row::where);
                member("icon", &Row::icon);
                member("color", &Row::color);
                member("picture", &Row::picture);
                member("is_current", &Row::is_current);
            }
        };

        void collect();
        void add_entities(const ecs::Entity& parent, const std::string& where);
        void add_assets();
        void add_meshes(const std::filesystem::path& file, const std::string& asset);
        void search();
        void show_rows();
        [[nodiscard]] Row row_at(std::size_t index) const;
        void press(int key);
        void choose(int index);

        EditorWindow& m_editor;
        Popups& m_popups;
        Thumbnails& m_thumbnails;
        const void* m_asker{nullptr};
        Slot m_slot;
        std::string m_current;
        std::vector<Candidate> m_candidates;
        std::vector<std::size_t> m_found;
        std::string m_searched;
        u32 m_seen_pictures{0};

        ui::Rows<Row> m_rows;
        ui::Value<std::string> m_query;
        ui::Value<int> m_chosen{0};
        ui::Value<int> m_height{0};
        ui::Value<bool> m_has_aim{false};
    };
} // namespace star::editor
