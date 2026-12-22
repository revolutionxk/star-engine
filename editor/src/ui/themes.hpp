#pragma once

#include <array>
#include <utility>

namespace star::editor {
    inline constexpr const char* SYSTEM_THEME = "system";
    inline constexpr const char* LIGHT_THEME = "daylight";
    inline constexpr const char* DARK_THEME = "graphite";
    inline constexpr const char* STILL_THEME = "still";

    inline constexpr std::array THEMES{std::pair{SYSTEM_THEME, "Match the system"}, std::pair{DARK_THEME, "Graphite"},
                                       std::pair{LIGHT_THEME, "Daylight"}, std::pair{"nebula", "Nebula"}};
} // namespace star::editor
