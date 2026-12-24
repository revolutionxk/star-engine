#pragma once

#include <filesystem>
#include <memory>

#include "guest.hpp"
#include "star/application/app_window.hpp"
#include "star/application/graphics_menu.hpp"
#include "star/application/graphics_settings.hpp"
#include "star/rendering/render_view.hpp"
#include "star/rendering/viewport.hpp"
#include "star/runtime/game.hpp"

namespace star::player {
    class PlayerWindow final : public application::AppWindow {
      public:
        PlayerWindow(runtime::Game& game, const Guest& guest);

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
        void show_game();
        void follow_editor();

        runtime::Game& m_game;
        const Guest& m_guest;
        scene::Scene* m_scene{nullptr};
        std::unique_ptr<rendering::Viewport> m_viewport;
        rendering::ViewId m_view{rendering::INVALID_VIEW};

        std::filesystem::path m_settings_file;
        application::GraphicsSettings m_settings;
        application::GraphicsSettings m_saved_settings;
        std::unique_ptr<application::GraphicsMenu> m_graphics;
        bool m_is_mouse_locked{false};
        f32 m_since_looked{0.0f};
    };
} // namespace star::player
