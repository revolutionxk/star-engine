#pragma once

#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#include "star/ui/canvas.hpp"

namespace star::ecs {
    class World;
} // namespace star::ecs

namespace star::graphics {
    class Device;
    struct Texture;
} // namespace star::graphics

namespace star::platform {
    class Input;
    class Window;
} // namespace star::platform

namespace star::rendering {
    class Renderer;
} // namespace star::rendering

namespace star::resources {
    class ResourceManager;
} // namespace star::resources

namespace star::ui {
    class Effects;
    class FramePainter;
    class InputRouter;
    class Presence;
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
        Canvas& create_canvas(const std::string& name, platform::Window& window);
        void destroy_canvas(const Canvas& canvas);

        [[nodiscard]] Canvas& game() const noexcept {
            return *m_game;
        }

        void show_screens_of(const ecs::World* world) const;
        void mount(const std::string& prefix, std::filesystem::path folder) const;
        void lend(const std::string& source, Handle<graphics::Texture> texture, const Vector2& size) const;
        void update() const;

        [[nodiscard]] bool is_using_mouse() const;
        [[nodiscard]] bool is_using_keyboard() const;

      private:
        friend class SideWindow;
        friend class ToolWindow;

        void fit_to_targets() const;
        void record() const;

        platform::Window& m_window;
        platform::Input& m_input;
        rendering::Renderer& m_target_renderer;

        std::unique_ptr<UiSystem> m_system;
        std::unique_ptr<Presence> m_presence;
        std::unique_ptr<Effects> m_effects;
        std::unique_ptr<UiFiles> m_files;
        std::unique_ptr<UiRenderer> m_renderer;
        std::unique_ptr<FramePainter> m_painter;
        std::vector<std::unique_ptr<Canvas>> m_canvases;
        Canvas* m_game{nullptr};
        std::unique_ptr<SceneScreens> m_screens;
        std::unique_ptr<InputRouter> m_router;
    };
} // namespace star::ui
