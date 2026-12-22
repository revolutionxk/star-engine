#pragma once

#include <filesystem>

#include <nlohmann/json_fwd.hpp>

#include "star/rendering/render_quality.hpp"

namespace star::application {
    struct GraphicsSettings {
        rendering::RenderQuality quality;
        bool vsync = true;
        bool limits_frames = false;
        u32 most_frames = 60;

        bool operator==(const GraphicsSettings&) const = default;

        [[nodiscard]] static GraphicsSettings load(const std::filesystem::path& file);
        void save(const std::filesystem::path& file) const;
    };

    void to_json(nlohmann::json& j, const GraphicsSettings& settings);
    void from_json(const nlohmann::json& j, GraphicsSettings& settings);
} // namespace star::application

namespace star {
    template<>
    struct reflection::TypeInfo<application::GraphicsSettings> {
        static constexpr std::string_view name = "GraphicsSettings";
        static constexpr auto fields = std::make_tuple(
            field("vsync", "Follow the screen", &application::GraphicsSettings::vsync) |
                attr::Tooltip{"Draws at the rate of the screen, without torn frames"},
            field("limits_frames", "Limit the frame rate", &application::GraphicsSettings::limits_frames),
            field("most_frames", "Frames per second", &application::GraphicsSettings::most_frames) |
                attr::EnabledBy{"limits_frames"} | attr::Range{5.0f, 500.0f} | attr::Speed{0.25f} |
                attr::Tooltip{"Only what is drawn. The physics keeps its own steps"});
    };
} // namespace star
