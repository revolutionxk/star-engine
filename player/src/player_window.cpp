#include "player_window.hpp"

#include "star/application/application.hpp"
#include "star/platform/system.hpp"
#include "star/rendering/renderer.hpp"
#include "star/resources/resource_manager.hpp"
#include "star/scene/scene_manager.hpp"
#include "star/ui/ui.hpp"

namespace star::player {
    PlayerWindow::PlayerWindow(runtime::Game& game)
        : AppWindow(game.title()), m_game(game),
          m_settings_file(platform::user_data_path(game.title()) / "graphics.json"),
          m_settings(application::GraphicsSettings::load(m_settings_file)), m_saved_settings(m_settings) {}

    bool PlayerWindow::on_initialize() {
        m_viewport = std::make_unique<rendering::Viewport>(device());
        m_view = renderer().add_view({.viewport = m_viewport.get(), .draw_debug = true});
        m_scene = &scenes().create_scene("Game");
        use(m_settings);
        m_graphics = std::make_unique<application::GraphicsMenu>(ui().game(), m_settings);
        application::Application::instance().game_loop().set_fixed_rate(m_game.physics_rate());

        const auto report = m_game.start(*m_scene, resources());
        if (!report) {
            STAR_LOG_ERROR(LogCategory::Game, "The game cannot start. {}", describe(report.error()));
            return false;
        }
        for (const auto& problem : report->problems)
            STAR_LOG_WARN(LogCategory::Game, "{}", problem);
        return true;
    }

    void PlayerWindow::on_shutdown() {
        m_graphics.reset();
        renderer().remove_view(m_view);
        m_viewport.reset();
    }

    void PlayerWindow::on_update(const f32) {
        const auto size = this->size();
        m_viewport->resize(static_cast<u32>(size.x), static_cast<u32>(size.y));
        m_graphics->update();
        use(m_settings);
        if (m_settings != m_saved_settings) {
            m_settings.save(m_settings_file);
            m_saved_settings = m_settings;
        }
    }

    void PlayerWindow::on_fixed_update(const f32 fixed_dt) {
        m_game.step(*m_scene, fixed_dt);
    }
} // namespace star::player
