#pragma once

#include <filesystem>
#include <string>

#include <nlohmann/json.hpp>

#include "star/application/graphics_settings.hpp"
#include "star/core/types.hpp"

namespace star::editor {
    struct Preferences {
        std::string theme{"system"};
        f32 zoom{1.0f};
        bool reduce_motion{false};
        bool show_grid{true};
        bool show_icons{true};
        bool show_outlines{true};
        bool show_navigation{false};
        bool show_colliders{false};
        bool reopen_project{true};
        bool snaps{false};
        f32 snap_move{0.25f};
        f32 snap_turn{15.0f};
        f32 snap_scale{0.1f};
        f32 fly_speed{5.0f};
        f32 fly_boost{3.0f};
        f32 look_speed{1.0f};
        f32 field_of_view{45.0f};
        u32 extra_players{0};
        bool players_join{true};
        bool has_server{false};
        application::GraphicsSettings graphics;
        nlohmann::json layout{};
        nlohmann::json own_layout{};

        static void describe(auto&& member) {
            member("theme", &Preferences::theme);
            member("zoom", &Preferences::zoom);
            member("reduce_motion", &Preferences::reduce_motion);
            member("show_grid", &Preferences::show_grid);
            member("show_icons", &Preferences::show_icons);
            member("show_outlines", &Preferences::show_outlines);
            member("show_colliders", &Preferences::show_colliders);
            member("show_navigation", &Preferences::show_navigation);
            member("snaps", &Preferences::snaps);
            member("snap_move", &Preferences::snap_move);
            member("snap_turn", &Preferences::snap_turn);
            member("snap_scale", &Preferences::snap_scale);
            member("fly_boost", &Preferences::fly_boost);
            member("look_speed", &Preferences::look_speed);
            member("reopen_project", &Preferences::reopen_project);
            member("fly_speed", &Preferences::fly_speed);
            member("field_of_view", &Preferences::field_of_view);
            member("extra_players", &Preferences::extra_players);
            member("players_join", &Preferences::players_join);
            member("has_server", &Preferences::has_server);
            member("graphics", &Preferences::graphics);
        }

        [[nodiscard]] static std::filesystem::path file();
        [[nodiscard]] static Preferences load(const std::filesystem::path& file);
        void save(const std::filesystem::path& file) const;
    };
} // namespace star::editor
