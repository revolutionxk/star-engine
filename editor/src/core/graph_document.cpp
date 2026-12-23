#include "graph_document.hpp"

#include <algorithm>
#include <utility>

#include "notifications.hpp"
#include "star/resources/resource_manager.hpp"

namespace star::editor {
    constexpr std::size_t MOST_STEPS_BACK = 200;

    void GraphDocument::open(const Handle<resources::AnimationGraph> graph) {
        m_handle = graph;
        m_before.reset();
        m_done.clear();
        m_undone.clear();
        ++m_structure;
    }

    resources::AnimationGraph* GraphDocument::graph() const {
        return m_resources.get(m_handle);
    }

    std::string GraphDocument::file() const {
        return m_resources.id_of(m_handle).name;
    }

    void GraphDocument::begin() {
        if (const auto* now = graph(); now && !m_before)
            m_before = *now;
        m_changes_the_pose = true;
    }

    void GraphDocument::commit() {
        update();
        m_changes_the_pose = false;
        if (graph() && m_before)
            keep(*std::exchange(m_before, std::nullopt));
    }

    void GraphDocument::begin_move() {
        begin();
        m_changes_the_pose = false;
    }

    void GraphDocument::commit_move() {
        if (graph() && m_before)
            keep(*std::exchange(m_before, std::nullopt));
    }

    void GraphDocument::change(const std::function<void(resources::AnimationGraph&)>& edit) {
        if (!graph())
            return;
        begin();
        edit(*graph());
        ++m_structure;
        commit();
    }

    void GraphDocument::update() {
        if (auto* now = graph(); now && m_before && m_changes_the_pose)
            ++now->revision;
    }

    void GraphDocument::keep(resources::AnimationGraph before) {
        if (graph_to_json(before) == graph_to_json(*graph()))
            return;
        m_done.push_back(std::move(before));
        if (m_done.size() > MOST_STEPS_BACK)
            m_done.erase(m_done.begin());
        m_undone.clear();
        save();
    }

    void GraphDocument::swap_with(History& from, History& to) {
        auto* now = graph();
        if (!now || from.empty() || m_before)
            return;
        const u32 revision = now->revision + 1;
        to.push_back(std::exchange(*now, std::move(from.back())));
        from.pop_back();
        now->revision = revision;
        ++m_structure;
        save();
    }

    void GraphDocument::undo() {
        swap_with(m_done, m_undone);
    }

    void GraphDocument::redo() {
        swap_with(m_undone, m_done);
    }

    void GraphDocument::save() const {
        if (const auto saved = m_resources.save_animation_graph(m_handle); !saved)
            m_notifications.error("The animation graph was not saved", describe(saved.error()));
    }

    std::vector<const resources::Rig*> GraphDocument::rigs() const {
        std::vector<const resources::Rig*> rigs;
        const auto* now = graph();
        if (!now)
            return rigs;
        auto sources = now->more_clips;
        sources.insert(sources.begin(), now->model);
        for (const auto& source : sources)
            if (!source.is_empty())
                if (const auto rig = m_resources.load_rig(source))
                    rigs.push_back(m_resources.get(*rig));
        return rigs;
    }

    std::vector<std::string> GraphDocument::clips() const {
        std::vector<std::string> names;
        for (const auto* rig : rigs())
            for (const auto& clip : rig->clips)
                if (!std::ranges::contains(names, clip.name))
                    names.push_back(clip.name);
        return names;
    }

    std::vector<std::string> GraphDocument::joints() const {
        std::vector<std::string> names;
        if (const auto* now = graph(); now && !now->model.is_empty())
            if (const auto rig = m_resources.load_rig(now->model))
                for (const auto& joint : m_resources.get(*rig)->joints)
                    names.push_back(joint.name);
        return names;
    }

    std::vector<std::string>
    GraphDocument::parameters(const std::initializer_list<resources::GraphParameter::Kind> kinds) const {
        std::vector<std::string> names;
        if (const auto* now = graph())
            for (const auto& parameter : now->parameters)
                if (std::ranges::contains(kinds, parameter.kind))
                    names.push_back(parameter.name);
        return names;
    }
} // namespace star::editor
