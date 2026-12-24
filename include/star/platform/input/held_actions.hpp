#pragma once

#include <map>
#include <string>
#include <string_view>

#include "star/core/types.hpp"

namespace star::platform {
    class HeldActions {
      public:
        void hold(std::string_view action, f32 value);
        void begin_frame();

        [[nodiscard]] f32 now(const std::string_view action) const {
            return value_in(m_now, action);
        }

        [[nodiscard]] f32 before(const std::string_view action) const {
            return value_in(m_before, action);
        }

      private:
        using Values = std::map<std::string, f32, std::less<>>;

        [[nodiscard]] static f32 value_in(const Values& values, std::string_view action);

        Values m_next;
        Values m_now;
        Values m_before;
    };
} // namespace star::platform
