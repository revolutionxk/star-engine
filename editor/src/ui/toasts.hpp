#pragma once

#include <string>
#include <vector>

#include "star/core/types.hpp"
#include "star/ui/model.hpp"

namespace star::editor {
    class Notifications;

    class Toasts {
      public:
        Toasts(ui::Model& model, Notifications& notifications);

        void update(f32 delta_time);

      private:
        struct Toast {
            u64 id{0};
            std::string title;
            std::string kind;
            std::vector<std::string> details;
            f32 leaving{0.0f};
            bool is_leaving{false};
            bool is_shown{true};

            bool operator==(const Toast&) const = default;

            static void describe(auto&& member) {
                member("id", &Toast::id);
                member("title", &Toast::title);
                member("kind", &Toast::kind);
                member("details", &Toast::details);
                member("is_leaving", &Toast::is_leaving);
                member("is_shown", &Toast::is_shown);
            }
        };

        Notifications& m_notifications;
        ui::Value<std::vector<Toast>> m_toasts;
    };
} // namespace star::editor
