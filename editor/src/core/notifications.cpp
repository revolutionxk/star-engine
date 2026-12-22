#include "notifications.hpp"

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
        show({.severity = Severity::Warning, .title = std::move(title), .details = std::move(details)});
    }

    void Notifications::error(std::string title, std::string reason) {
        STAR_LOG_ERROR(LogCategory::Editor, "{}. {}", title, reason);
        show({.severity = Severity::Error, .title = std::move(title), .details = {std::move(reason)}});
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

    void Notifications::show(Notification notification) {
        if (m_visible.size() == MAX_VISIBLE)
            m_visible.erase(m_visible.begin());
        notification.id = m_next_id++;
        m_visible.push_back(std::move(notification));
    }
} // namespace star::editor
