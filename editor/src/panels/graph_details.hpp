#pragma once

#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "../core/graph_document.hpp"
#include "../ui/properties.hpp"
#include "graph_board.hpp"

namespace star::editor {
    class GraphDetails {
      public:
        using Player = std::function<animation::GraphPlayer*()>;

        GraphDetails(GraphDocument& document, PropertyInstancer& instancer, Popups& popups, ColorPicker& colors,
                     Player player);

        void show_in(ui::Model& model) {
            m_sheet.show_in(model);
        }

        void update(const GraphPath& path, GraphSelection& selection);

        void forget() {
            m_shown.reset();
        }

      private:
        struct Shown {
            u32 structure{0};
            GraphPath path;
            GraphSelection selection;
            std::string clip;

            bool operator==(const Shown&) const = default;
        };

        void build(GraphSelection& selection);
        void add_graph();
        void add_node(u32 id);
        void add_points(PropertyList& list, u32 id);
        void add_plane(PropertyList& list, u32 id);
        void add_clip_events(const std::string& clip, u32 id);
        void add_state(u32 index, GraphSelection& selection);
        void add_transition(std::size_t index);
        void add_conditions(PropertyList& list, std::size_t index);
        void add_parameter(GraphSelection& selection);
        void add_name(PropertyList& list, std::function<std::string()> name,
                      std::function<void(const std::string&)> rename);
        void add_row(PropertyList& list, MakeField make);
        void add_model(PropertyList& list, const std::string& label, std::function<std::string()> name,
                       std::function<void(resources::AnimationGraph&, const resources::AssetId&)> use);

        [[nodiscard]] std::string clip_in(const GraphPath& path, const GraphSelection& selection) const;
        [[nodiscard]] resources::GraphNode* node(u32 id) const;
        [[nodiscard]] resources::MachineNode* machine() const;
        [[nodiscard]] resources::GraphTransition* transition(std::size_t index) const;
        [[nodiscard]] f32 phase_of(u32 id) const;
        [[nodiscard]] std::vector<std::string> names_for(std::string_view field) const;

        GraphDocument& m_document;
        Popups& m_popups;
        PropertySheet m_sheet;
        Edit m_edit;
        std::optional<Shown> m_shown;
        Player m_player;
    };
} // namespace star::editor
