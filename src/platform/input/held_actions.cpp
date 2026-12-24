#include "star/platform/input/held_actions.hpp"

#include <algorithm>
#include <utility>

namespace star::platform {
    void HeldActions::hold(const std::string_view action, const f32 value) {
        auto& held = m_next[std::string{action}];
        held = std::max(held, std::clamp(value, 0.0f, 1.0f));
    }

    void HeldActions::begin_frame() {
        m_before = std::exchange(m_now, std::exchange(m_next, {}));
    }

    f32 HeldActions::value_in(const Values& values, const std::string_view action) {
        const auto it = values.find(action);
        return it != values.end() ? it->second : 0.0f;
    }
} // namespace star::platform
