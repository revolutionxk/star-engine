#pragma once

#include <string>
#include <utility>
#include <vector>

#include "severity.hpp"
#include "star/core/types.hpp"

namespace star::editor {
    struct Notification {
        u64 id{0};
        Severity severity{Severity::Info};
        std::string title;
        std::vector<std::string> details;
        f32 time_left{0.0f};
    };

    class Notifications {
      public:
        void info(std::string title);
        void warn(std::string title, std::vector<std::string> details);
        u64 error(std::string title, std::string reason);

        void dismiss(u64 id);
        void update(f32 delta_time);

        [[nodiscard]] const std::vector<Notification>& visible() const noexcept {
            return m_visible;
        }

      private:
        static constexpr f32 INFO_SECONDS = 4.0f;
        static constexpr std::size_t MAX_VISIBLE = 5;
        static constexpr std::ptrdiff_t MAX_DETAILS = 4;

        u64 show(Notification notification);

        std::vector<Notification> m_visible;
        u64 m_next_id{1};
    };
} // namespace star::editor
