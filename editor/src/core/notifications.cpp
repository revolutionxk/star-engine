#include "notifications.hpp"

#include <iterator>

#include "star/core/logger.hpp"

namespace star::editor {
    void Notifications::info(std::string title) {
        STAR_LOG_INFO(LogCategory::Editor, "{}", title);
        show({.severity = Severity::Info, .title = std::move(title), .time_left = INFO_SECONDS});
    }

    void Notifications::warn(std::string title, std::vector<std::string> details) {
        STAR_LOG_WARN(LogCategory::Editor, "{}", title);
        for (const auto& detail : details)
            STAR_LOG_WARN(LogCategory::Editor, "  {}", detail);
        if (const auto rest = std::ssize(details) - MAX_DETAILS; rest > 1) {
            details.resize(MAX_DETAILS);
            details.push_back("And " + std::to_string(rest) + " more, in the console");
        }
        show({.severity = Severity::Warning, .title = std::move(title), .details = std::move(details)});
    }

    u64 Notifications::error(std::string title, std::string reason) {
        STAR_LOG_ERROR(LogCategory::Editor, "{}. {}", title, reason);
        return show({.severity = Severity::Error, .title = std::move(title), .details = {std::move(reason)}});
    }

    void Notifications::dismiss(const u64 id) {
        std::erase_if(m_visible, [id](const Notification& notification) { return notification.id == id; });
    }

    void Notifications::update(const f32 delta_time) {
        std::erase_if(m_visible, [delta_time](Notification& notification) {
            if (notification.severity != Severity::Info)
                return false;
            notification.time_left -= delta_time;
            return notification.time_left <= 0.0f;
        });
    }

    u64 Notifications::show(Notification notification) {
        if (m_visible.size() == MAX_VISIBLE)
            m_visible.erase(m_visible.begin());
        notification.id = m_next_id++;
        m_visible.push_back(std::move(notification));
        return m_visible.back().id;
    }
} // namespace star::editor
