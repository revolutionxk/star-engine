#include "toasts.hpp"

#include <algorithm>

#include "../core/notifications.hpp"

namespace star::editor {
    constexpr f32 LEAVING_SECONDS = 0.2f;

    static const char* kind_of(const Severity severity) {
        switch (severity) {
            case Severity::Error:
                return "error";
            case Severity::Warning:
                return "warning";
            case Severity::Info:
                break;
        }
        return "info";
    }

    Toasts::Toasts(ui::Model& model, Notifications& notifications) : m_notifications(notifications) {
        model.show("toasts", m_toasts);
        model.on("dismiss", [this](const u64 id) { m_notifications.dismiss(id); });
    }

    void Toasts::update(const f32 delta_time) {
        const auto& visible = m_notifications.visible();
        auto toasts = *m_toasts;
        for (const auto& notification : visible)
            if (!std::ranges::contains(toasts, notification.id, &Toast::id))
                toasts.push_back({.id = notification.id,
                                  .title = notification.title,
                                  .kind = kind_of(notification.severity),
                                  .details = notification.details});

        for (auto& toast : toasts) {
            toast.is_leaving = !std::ranges::contains(visible, toast.id, &Notification::id);
            if (!toast.is_leaving || !toast.is_shown)
                continue;
            toast.leaving += delta_time;
            toast.is_shown = toast.leaving < LEAVING_SECONDS;
        }
        while (!toasts.empty() && !toasts.back().is_shown)
            toasts.pop_back();
        m_toasts = std::move(toasts);
    }
} // namespace star::editor
