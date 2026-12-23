#pragma once

#include <filesystem>
#include <memory>

#include "star/application/app_window.hpp"
#include "star/application/graphics_menu.hpp"
#include "star/application/graphics_settings.hpp"
#include "star/application/loading_view.hpp"
#include "star/rendering/render_view.hpp"
#include "star/rendering/viewport.hpp"
#include "star/runtime/game.hpp"

namespace star::player {
    class PlayerWindow final : public application::AppWindow {
      public:
        explicit PlayerWindow(runtime::Game& game);

      protected:
        bool on_initialize() override;
        void on_shutdown() override;
        void on_update(f32 delta_time) override;
        void on_fixed_update(f32 fixed_dt) override;
        void on_frame(f32 delta_time, f32 alpha) override;

        [[nodiscard]] bool uses_imgui() const override {
            return false;
        }

      private:
        void continue_loading(f32 delta_time);

        runtime::Game& m_game;
        scene::Scene* m_scene{nullptr};
        std::unique_ptr<rendering::Viewport> m_viewport;
        rendering::ViewId m_view{rendering::INVALID_VIEW};

        std::filesystem::path m_settings_file;
        application::GraphicsSettings m_settings;
        application::GraphicsSettings m_saved_settings;
        std::unique_ptr<application::GraphicsMenu> m_graphics;
        std::unique_ptr<application::LoadingView> m_loading;
        bool m_is_scene_there{false};
        bool m_is_mouse_locked{false};
    };
} // namespace star::player
