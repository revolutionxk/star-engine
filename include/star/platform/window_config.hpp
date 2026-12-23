#pragma once

namespace star::platform {
    enum class WindowMode {
        Windowed,
        Fullscreen,
        Borderless
    };

    struct VideoMode {
        Vector2 size{1280, 720};
        int display_index{0};
        WindowMode mode{WindowMode::Windowed};
        bool resizable{true};
        bool vsync{true};

        bool operator==(const VideoMode& other) const {
            return size == other.size && display_index == other.display_index && mode == other.mode &&
                   vsync == other.vsync;
        }

        bool operator!=(const VideoMode& other) const {
            return !(*this == other);
        }
    };

    enum class TitleBar {
        System,
        Custom
    };

    struct WindowConfiguration {
        std::string title = "Star Engine Application";
        VideoMode video_mode{};
        TitleBar title_bar{TitleBar::System};
        std::optional<Vector2> position{};
        bool takes_focus{true};
        bool starts_hidden{false};
    };
} // namespace star::platform
