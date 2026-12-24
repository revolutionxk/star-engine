#include "guest.hpp"

#include <algorithm>

#include "star/platform/system.hpp"

namespace star::player {
    static const Vector2 WINDOW_SIZE{960.0f, 540.0f};
    constexpr f32 WINDOW_STEP = 44.0f;

    std::filesystem::path Guest::files_of(const std::string& title) const {
        if (is_from_editor)
            return folder;
        const auto files = platform::user_data_path(title);
        return is_server() ? files / "Server" : files;
    }

    application::GraphicsSettings Guest::graphics(const std::filesystem::path& file) const {
        std::error_code ec;
        if (!is_server() && (!is_from_editor || std::filesystem::exists(file, ec)))
            return application::GraphicsSettings::load(file);
        application::GraphicsSettings light;
        light.quality = rendering::RenderQuality::of(rendering::QualityLevel::Low);
        light.limits_frames = true;
        light.most_frames = 60;
        return light;
    }

    platform::WindowConfiguration Guest::window(const std::string& title) const {
        if (!is_from_editor)
            return {.title = title};
        const f32 step = WINDOW_STEP * static_cast<f32>(std::max(number, 1));
        return {.title = title + " - player " + std::to_string(number),
                .video_mode = {.size = WINDOW_SIZE},
                .position = Vector2{step, step},
                .takes_focus = false};
    }
} // namespace star::player
