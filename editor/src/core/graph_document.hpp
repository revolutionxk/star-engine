#pragma once

#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "graph_edits.hpp"
#include "star/core/handle.hpp"

namespace star::resources {
    class ResourceManager;
    struct Rig;
} // namespace star::resources

namespace star::editor {
    class Notifications;

    class GraphDocument {
      public:
        GraphDocument(resources::ResourceManager& resources, Notifications& notifications)
            : m_resources(resources), m_notifications(notifications) {}

        void open(Handle<resources::AnimationGraph> graph);

        [[nodiscard]] resources::AnimationGraph* graph() const;
        [[nodiscard]] std::string file() const;

        [[nodiscard]] Handle<resources::AnimationGraph> handle() const noexcept {
            return m_handle;
        }

        [[nodiscard]] u32 structure() const noexcept {
            return m_structure;
        }

        void begin();
        void commit();
        void begin_move();
        void commit_move();
        void change(const std::function<void(resources::AnimationGraph&)>& edit);
        void update();

        [[nodiscard]] bool can_undo() const noexcept {
            return !m_done.empty();
        }

        [[nodiscard]] bool can_redo() const noexcept {
            return !m_undone.empty();
        }

        void undo();
        void redo();

        [[nodiscard]] std::vector<const resources::Rig*> rigs() const;
        [[nodiscard]] std::vector<std::string> clips() const;
        [[nodiscard]] std::vector<std::string> joints() const;
        [[nodiscard]] std::vector<std::string>
        parameters(std::initializer_list<resources::GraphParameter::Kind> kinds) const;

      private:
        using History = std::vector<resources::AnimationGraph>;

        void keep(resources::AnimationGraph before);
        void swap_with(History& from, History& to);
        void save() const;

        resources::ResourceManager& m_resources;
        Notifications& m_notifications;
        Handle<resources::AnimationGraph> m_handle;
        std::optional<resources::AnimationGraph> m_before;
        bool m_changes_the_pose{false};
        History m_done;
        History m_undone;
        u32 m_structure{0};
    };
} // namespace star::editor
