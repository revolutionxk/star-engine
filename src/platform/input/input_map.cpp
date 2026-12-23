#include "star/platform/input/input_map.hpp"

#include <utility>

#include "star/core/json_file.hpp"
#include "star/core/logger.hpp"

namespace star::platform {
    void InputMap::use(GameActions actions) {
        m_from_project = std::move(actions);
        read_changes();
    }

    void InputMap::keep_changes_in(std::filesystem::path file) {
        m_file = std::move(file);
        read_changes();
    }

    void InputMap::rebind(const std::string_view action, std::vector<InputBinding> bindings) {
        if (auto* changed = find_action(m_actions, action)) {
            changed->bindings = std::move(bindings);
            save_changes();
        }
    }

    void InputMap::reset() {
        m_actions = m_from_project;
        save_changes();
    }

    void InputMap::read_changes() {
        m_actions = m_from_project;
        std::error_code ec;
        if (m_file.empty() || !std::filesystem::exists(m_file, ec))
            return;
        const auto document = read_json(m_file);
        if (!document)
            return;
        for (auto& [name, bindings] : read_actions(*document))
            if (auto* action = find_action(m_actions, name))
                action->bindings = std::move(bindings);
    }

    void InputMap::save_changes() const {
        if (m_file.empty())
            return;
        GameActions changes;
        for (const auto& action : m_actions)
            if (const auto* original = find_action(m_from_project, action.name); original && *original != action)
                changes.push_back(action);
        std::error_code ec;
        std::filesystem::create_directories(m_file.parent_path(), ec);
        if (const auto error = write_file(m_file, write_actions(changes).dump(4)))
            STAR_LOG_WARN(LogCategory::Platform, "The controls were not saved. {}", error.message());
    }
} // namespace star::platform
