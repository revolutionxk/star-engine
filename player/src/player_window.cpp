#include "player_window.hpp"

#include "star/application/application.hpp"
#include "star/audio/audio_system.hpp"
#include "star/platform/system.hpp"
#include "star/rendering/renderer.hpp"
#include "star/resources/resource_manager.hpp"
#include "star/scene/scene_manager.hpp"
#include "star/ui/ui.hpp"

namespace star::player {
    constexpr f32 SECONDS_BETWEEN_LOOKS = 0.5f;

    PlayerWindow::PlayerWindow(runtime::Game& game, const Guest& guest)
        : AppWindow(guest.window(game.title())), m_game(game), m_guest(guest),
          m_settings_file(guest.files_of(game.title()) / "graphics.json"), m_settings(guest.graphics(m_settings_file)),
          m_saved_settings(m_settings) {}

    bool PlayerWindow::on_initialize() {
        m_scene = &scenes().create_scene("Game");
        use(m_settings);
        m_graphics = std::make_unique<application::GraphicsMenu>(ui().game(), m_settings);
        application::Application::instance().game_loop().set_fixed_rate(m_game.settings().physics_rate);

        m_game.simulation().keep_files_in(m_guest.files_of(m_game.title()));
        m_game.simulation().play_as(m_guest.part);
        if (!m_guest.is_server())
            show_game();
        const auto started = m_game.start(*m_scene, resources(), scripting::ScriptFolders::in(platform::base_path()));
        if (!started)
            STAR_LOG_ERROR(LogCategory::Game, "The scripts cannot start. {}", describe(started.error()));
        return started.has_value();
    }

    void PlayerWindow::show_game() {
        m_viewport = std::make_unique<rendering::Viewport>(device());
        m_view = renderer().add_view({.viewport = m_viewport.get()});
        m_game.simulation().show_screens_on(ui().game());
        m_game.simulation().draw_with(renderer());
        renderer().start_gradually();
    }

    void PlayerWindow::on_shutdown() {
        m_game.stop();
        m_graphics.reset();
        if (m_viewport)
            renderer().remove_view(m_view);
        m_viewport.reset();
    }

    void PlayerWindow::follow_editor() {
        m_game.simulation().audio().engine().set_heard(is_focused() && !m_guest.is_server());
        if (m_since_looked < SECONDS_BETWEEN_LOOKS)
            return;
        m_since_looked = 0.0f;
        m_game.follow_code(*m_scene, resources());
    }

    void PlayerWindow::on_update(const f32 delta_time) {
        m_since_looked += delta_time;
        if (m_guest.is_from_editor)
            follow_editor();
        use(m_settings);
        if (m_guest.is_server())
            return;
        const auto size = this->size();
        m_viewport->resize(static_cast<u32>(size.x), static_cast<u32>(size.y));
        m_game.simulation().listen_to({.source = &application::Application::instance().input(),
                                       .size = size / window().pixel_density(),
                                       .insets = window().safe_insets()});
        m_graphics->update();
        if (m_settings != m_saved_settings) {
            m_settings.save(m_settings_file);
            m_saved_settings = m_settings;
        }
    }

    void PlayerWindow::on_fixed_update(const f32 fixed_dt) {
        m_game.simulation().fixed_update(fixed_dt);
    }

    void PlayerWindow::on_frame(const f32 delta_time, const f32 alpha) {
        m_game.simulation().update(delta_time, alpha);
        if (!m_guest.is_server())
            m_game.simulation().overlay().draw(renderer().overlays());
        if (const bool is_locked = m_game.simulation().locks_mouse();
            std::exchange(m_is_mouse_locked, is_locked) != is_locked)
            window().set_relative_mouse_mode(is_locked);
        if (m_game.simulation().wants_to_quit())
            application::Application::instance().quit();
        if (m_game.simulation().has_failed())
            application::Application::instance().quit(EXIT_FAILURE);
    }
} // namespace star::player
