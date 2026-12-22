#pragma once

#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#include "star/platform/input/input.hpp"
#include "star/ui/canvas.hpp"

namespace star::ecs {
    class World;
} // namespace star::ecs

namespace star::platform {
    class Window;
} // namespace star::platform

namespace star::rendering {
    class Renderer;
} // namespace star::rendering

namespace star::resources {
    class ResourceManager;
} // namespace star::resources

namespace star::ui {
    class SceneScreens;
    class UiFiles;
    class UiRenderer;
    class UiSystem;

    class Ui {
      public:
        Ui(graphics::Device& device, resources::ResourceManager& resources, rendering::Renderer& renderer,
           platform::Input& input, platform::Window& window);
        ~Ui();

        Ui(const Ui&) = delete;
        Ui& operator=(const Ui&) = delete;

        Canvas& create_canvas(const std::string& name);
        void destroy_canvas(const Canvas& canvas);

        [[nodiscard]] Canvas& game() const noexcept {
            return *m_game;
        }

        void show_screens_of(const ecs::World* world) const;
        void mount(const std::string& prefix, std::filesystem::path folder) const;
        void update() const;

        [[nodiscard]] bool is_using_mouse() const;
        [[nodiscard]] bool is_using_keyboard() const;

      private:
        void listen(platform::Input& input);
        void fit_to_targets() const;

        bool on_key(const platform::KeyEvent& event) const;
        bool on_text(const platform::TextEvent& event) const;
        bool on_mouse_button(const platform::MouseButtonEvent& event);
        void on_mouse_move(const platform::MouseMoveEvent& event) const;
        bool on_scroll(const platform::MouseScrollEvent& event) const;

        [[nodiscard]] int modifiers() const;

        platform::Input& m_input;
        platform::Window& m_window;
        rendering::Renderer& m_target_renderer;

        std::unique_ptr<UiSystem> m_system;
        std::unique_ptr<UiFiles> m_files;
        std::unique_ptr<UiRenderer> m_renderer;
        std::vector<std::unique_ptr<Canvas>> m_canvases;
        Canvas* m_game{nullptr};
        std::unique_ptr<SceneScreens> m_screens;
        Canvas* m_pressed_on{nullptr};

        EventListenerHandle m_key_listener;
        EventListenerHandle m_text_listener;
        EventListenerHandle m_mouse_button_listener;
        EventListenerHandle m_mouse_move_listener;
        EventListenerHandle m_scroll_listener;
    };
} // namespace star::ui
