#pragma once

#include <filesystem>
#include <string>

#include <nlohmann/json.hpp>

#include "star/core/types.hpp"

namespace star::editor {
    struct Preferences {
        std::string theme{"system"};
        f32 zoom{1.0f};
        bool reduce_motion{false};
        bool show_grid{true};
        bool reopen_project{true};
        f32 fly_speed{5.0f};
        f32 field_of_view{45.0f};
        nlohmann::json layout{};

        static void describe(auto&& member) {
            member("theme", &Preferences::theme);
            member("zoom", &Preferences::zoom);
            member("reduce_motion", &Preferences::reduce_motion);
            member("show_grid", &Preferences::show_grid);
            member("reopen_project", &Preferences::reopen_project);
            member("fly_speed", &Preferences::fly_speed);
            member("field_of_view", &Preferences::field_of_view);
        }

        [[nodiscard]] static std::filesystem::path file();
        [[nodiscard]] static Preferences load(const std::filesystem::path& file);
        void save(const std::filesystem::path& file) const;
    };
} // namespace star::editor
