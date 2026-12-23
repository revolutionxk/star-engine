#pragma once

#include <map>
#include <optional>
#include <string>
#include <vector>

#include "../core/graph_document.hpp"
#include "../ui/panel.hpp"
#include "graph_board.hpp"
#include "graph_details.hpp"
#include "star/ecs/entity.hpp"
#include "star/platform/menu.hpp"

namespace star::editor {
    class EditorWindow;

    class GraphPanel final : public Panel {
      public:
        GraphPanel(EditorWindow& editor, PropertyInstancer& instancer, Popups& popups, ColorPicker& colors);
        ~GraphPanel() override;

        [[nodiscard]] std::string view() const override {
            return "graph";
        }

        void show_in(ui::Model& model) override;
        void attach(Rml::Element& root) override;
        void update(f32 delta_time) override;
        [[nodiscard]] std::optional<EditTools> edit_tools() override;
        bool press(platform::KeyCode key) override;

        void open(const std::string& asset);

      private:
        struct View {
            Vector2 origin;
            f32 zoom{1.0f};

            bool operator==(const View&) const = default;
        };

        struct PinRow {
            std::string name;
            bool is_linked{false};

            bool operator==(const PinRow&) const = default;

            static void describe(auto&& member) {
                member("name", &PinRow::name);
                member("is_linked", &PinRow::is_linked);
            }
        };

        struct Box {
            std::string look;
            std::string title;
            std::string icon;
            std::string color;
            f32 left{0.0f};
            f32 top{0.0f};
            bool has_exit{true};
            bool is_start{false};
            bool is_selected{false};
            std::vector<PinRow> pins;

            bool operator==(const Box&) const = default;

            static void describe(auto&& member) {
                member("look", &Box::look);
                member("title", &Box::title);
                member("icon", &Box::icon);
                member("color", &Box::color);
                member("left", &Box::left);
                member("top", &Box::top);
                member("has_exit", &Box::has_exit);
                member("is_start", &Box::is_start);
                member("is_selected", &Box::is_selected);
                member("pins", &Box::pins);
            }
        };

        struct Live {
            f32 weight{0.0f};
            f32 phase{0.0f};

            bool operator==(const Live&) const = default;

            static void describe(auto&& member) {
                member("weight", &Live::weight);
                member("phase", &Live::phase);
            }
        };

        struct ParameterRow {
            int key{0};
            std::string name;
            std::string icon;
            std::string color;
            bool is_tall{false};
            bool is_selected{false};

            bool operator==(const ParameterRow&) const = default;

            static void describe(auto&& member) {
                member("key", &ParameterRow::key);
                member("name", &ParameterRow::name);
                member("icon", &ParameterRow::icon);
                member("color", &ParameterRow::color);
                member("is_tall", &ParameterRow::is_tall);
                member("is_selected", &ParameterRow::is_selected);
            }
        };

        struct Gesture {
            enum class Kind : u8 {
                Pan,
                Move,
                Wire,
                Frame,
            };

            Kind kind{Kind::Pan};
            Vector2 pressed;
            Vector2 mouse;
            u32 item{0};
            std::size_t pin{0};
            bool starts_at_input{false};
            bool adds{false};
            bool clears{false};
            bool has_moved{false};
            std::map<u32, Vector2> places;
            Vector2 view;
        };

        struct SidePress {
            int button{0};
            Vector2 pressed;
            Vector2 view;
            bool has_moved{false};
        };

        void press_board(Rml::Event& event);
        void drag_board(const Vector2& mouse);
        void release_board();
        void double_click(const Vector2& mouse);
        void scroll(Rml::Event& event);
        void move_items(const Vector2& way);
        void finish_wire();
        void pan_with(SidePress& press, const Vector2& mouse);
        void release_side(const Vector2& mouse);

        void enter(u32 item);
        void leave_to(std::size_t depth);
        void frame(const std::vector<u32>& items);
        void keep_selection_in_sight();
        void select_item(u32 item, bool adds);
        void duplicate_selection();
        void remove_selection();
        void add_parameter(resources::GraphParameter::Kind kind);

        void open_menu(const Vector2& mouse);
        [[nodiscard]] std::vector<platform::MenuItem> item_menu(u32 item);
        [[nodiscard]] std::vector<platform::MenuItem> add_menu(const Vector2& place, std::optional<Gesture> wire = {});
        void add(resources::GraphNodeBody body, const Vector2& place, const std::optional<Gesture>& wire);
        void add_state(const std::string& name, resources::PoseGraph graph, const Vector2& place,
                       const std::optional<Gesture>& wire);

        void keep_path_valid();
        void keep_selection_valid();
        void find_target();
        void show_parameters();
        void show_board();
        void show_trail();
        [[nodiscard]] MakeField field_of(const resources::GraphParameter& parameter);
        [[nodiscard]] Vector2 place_at(const Vector2& mouse) const;
        [[nodiscard]] f32 units() const;
        [[nodiscard]] resources::PoseGraph* poses() const;
        [[nodiscard]] resources::MachineNode* machine() const;
        [[nodiscard]] animation::GraphPlayer* player() const;
        void rewind_target();

        EditorWindow& m_editor;
        PropertyInstancer& m_instancer;
        Popups& m_popups;
        GraphDocument m_document;
        GraphDetails m_details;
        GraphBoard m_layout;

        GraphPath m_path;
        GraphSelection m_selection;
        std::map<GraphPath, View> m_views;
        View m_view;
        std::optional<Gesture> m_gesture;
        std::optional<SidePress> m_side_press;
        f32 m_scrolled{0.0f};
        int m_frames_to_settle{0};
        f32 m_board_width{0.0f};
        ecs::Entity m_target;
        bool m_is_previewed{false};
        std::vector<resources::GraphParameter> m_shown_parameters;
        std::vector<int> m_parameter_keys;

        Rml::Element* m_root{nullptr};
        Rml::Element* m_board{nullptr};
        Rml::Element* m_wires{nullptr};
        ui::Value<bool> m_is_open{false};
        ui::Value<bool> m_is_machine{false};
        ui::Value<bool> m_has_details{false};
        ui::Value<bool> m_is_narrow{false};
        ui::Value<bool> m_is_playing{true};
        ui::Value<bool> m_is_game{false};
        ui::Value<std::string> m_target_name;
        ui::Value<std::string> m_state;
        ui::Value<f32> m_zoom{1.0f};
        ui::Value<std::vector<std::string>> m_trail;
        ui::Value<std::vector<Box>> m_boxes;
        ui::Value<std::vector<Live>> m_lives;
        ui::Value<std::vector<ParameterRow>> m_parameters;
    };
} // namespace star::editor
