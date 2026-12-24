#pragma once

#include <memory>
#include <string>

#include "layer_stack.hpp"
#include "star/application/frame_watch.hpp"
#include "star/core/stage_times.hpp"
#include "star/core/types.hpp"
#include "star/platform/window.hpp"
#include "star/platform/window_config.hpp"
#include "star/rendering/render_scene.hpp"
#include "star/scene/scene_render_extractor.hpp"
#include "window_manager.hpp"

namespace star::graphics {
    class Device;
} // namespace star::graphics

namespace star::rendering {
    class Renderer;
} // namespace star::rendering

namespace star::resources {
    class ResourceManager;
} // namespace star::resources

namespace star::scene {
    class SceneManager;
} // namespace star::scene

namespace star::ui {
    class Ui;
} // namespace star::ui

namespace star::application {
    struct GraphicsSettings;

    class AppWindow {
      public:
        explicit AppWindow(platform::WindowConfiguration config);
        explicit AppWindow(std::string title);
        virtual ~AppWindow();

        AppWindow(const AppWindow&) = delete;
        AppWindow& operator=(const AppWindow&) = delete;

        bool initialize();
        void shutdown();
        void update(f32 delta_time);
        void fixed_update(f32 fixed_dt);
        void render(f32 delta_time, f32 alpha);

        void use(const GraphicsSettings& settings) const;

        void push_layer(std::unique_ptr<Layer> layer);
        void push_overlay(std::unique_ptr<Layer> overlay);
        void pop_layer(Layer* layer);
        void pop_overlay(Layer* overlay);

        void show() const;
        void hide() const;
        void focus() const;
        void close() const;

        [[nodiscard]] bool is_open() const;
        [[nodiscard]] bool is_focused() const;
        [[nodiscard]] Vector2 size() const;

        [[nodiscard]] const std::string& title() const noexcept {
            return m_configuration.title;
        }

        [[nodiscard]] platform::Window& window() const noexcept {
            return *m_window;
        }

        [[nodiscard]] graphics::Device& device() const noexcept {
            return *m_device;
        }

        [[nodiscard]] rendering::Renderer& renderer() const noexcept {
            return *m_renderer;
        }

        [[nodiscard]] scene::SceneManager& scenes() const noexcept {
            return *m_scenes;
        }

        [[nodiscard]] resources::ResourceManager& resources() const noexcept {
            return *m_resources;
        }

        [[nodiscard]] ui::Ui& ui() const noexcept {
            return *m_ui;
        }

        [[nodiscard]] StageTimes& times() noexcept {
            return m_times;
        }

      protected:
        virtual bool on_initialize() {
            return true;
        }

        virtual void on_shutdown() {}

        virtual void on_update(f32 /*delta_time*/) {}

        virtual void on_fixed_update(f32 /*fixed_dt*/) {}

        virtual void on_frame(f32 /*delta_time*/, f32 /*alpha*/) {}

        virtual void on_render() {}

        [[nodiscard]] virtual f32 time_scale() const {
            return 1.0f;
        }

        [[nodiscard]] virtual bool uses_imgui() const {
            return true;
        }

      private:
        bool create_subsystems();
        void destroy_subsystems();
        void add_imgui_pass();
        void attach_imgui();
        void resize(u32 width, u32 height) const;
        void watch_frames(f32 delta_time);

        platform::WindowConfiguration m_configuration;
        WindowId m_window_id{INVALID_WINDOW_ID};
        platform::Window* m_window{nullptr};

        std::unique_ptr<graphics::Device> m_device;
        std::unique_ptr<resources::ResourceManager> m_resources;
        std::unique_ptr<rendering::Renderer> m_renderer;
        std::unique_ptr<scene::SceneManager> m_scenes;
        std::unique_ptr<ui::Ui> m_ui;

        scene::SceneRenderExtractor m_scene_extractor;
        FrameWatch m_frame_watch;
        StageTimes m_times;
        rendering::RenderScene m_render_scene{};
        LayerStack m_layers;

        bool m_initialized{false};
    };
} // namespace star::application
