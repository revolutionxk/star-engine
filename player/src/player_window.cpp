#include "player_window.hpp"

#include "star/application/application.hpp"
#include "star/platform/system.hpp"
#include "star/rendering/renderer.hpp"
#include "star/resources/resource_manager.hpp"
#include "star/scene/scene_manager.hpp"
#include "star/ui/ui.hpp"

namespace star::player {
    constexpr std::chrono::milliseconds TIME_TO_UPLOAD{10};

    PlayerWindow::PlayerWindow(runtime::Game& game)
        : AppWindow(game.title()), m_game(game),
          m_settings_file(platform::user_data_path(game.title()) / "graphics.json"),
          m_settings(application::GraphicsSettings::load(m_settings_file)), m_saved_settings(m_settings) {}

    bool PlayerWindow::on_initialize() {
        m_viewport = std::make_unique<rendering::Viewport>(device());
        m_view = renderer().add_view({.viewport = m_viewport.get()});
        m_scene = &scenes().create_scene("Game");
        use(m_settings);
        m_graphics = std::make_unique<application::GraphicsMenu>(ui().game(), m_settings);
        application::Application::instance().game_loop().set_fixed_rate(m_game.settings().physics_rate);

        m_game.simulation().keep_files_in(platform::user_data_path(m_game.title()));
        m_game.simulation().show_screens_on(ui().game());
        m_loading = std::make_unique<application::LoadingView>(ui().game(), m_game.title());
        renderer().start_gradually();
        const auto loaded = m_game.load(*m_scene, resources(), scripting::ScriptFolders::in(platform::base_path()));
        if (!loaded)
            STAR_LOG_ERROR(LogCategory::Game, "The game cannot start. {}", describe(loaded.error()));
        return loaded.has_value();
    }

    void PlayerWindow::continue_loading(const f32 delta_time) {
        if (!m_loading)
            return;
        if (!m_is_scene_there) {
            const auto loaded = m_game.continue_loading(TIME_TO_UPLOAD);
            if (!loaded) {
                STAR_LOG_ERROR(LogCategory::Game, "The game cannot start. {}", describe(loaded.error()));
                application::Application::instance().quit(EXIT_FAILURE);
                return;
            }
            m_is_scene_there = *loaded;
            if (m_is_scene_there)
                renderer().start_gradually();
        } else if (!m_loading->is_leaving() && !renderer().is_starting()) {
            m_game.start();
            m_loading->leave();
        }
        m_loading->update(m_game.loading_progress(), delta_time);
        if (m_loading->is_gone())
            m_loading.reset();
    }

    void PlayerWindow::on_shutdown() {
        m_game.stop();
        m_loading.reset();
        m_graphics.reset();
        renderer().remove_view(m_view);
        m_viewport.reset();
    }

    void PlayerWindow::on_update(const f32 delta_time) {
        continue_loading(delta_time);
        const auto size = this->size();
        m_viewport->resize(static_cast<u32>(size.x), static_cast<u32>(size.y));
        m_game.simulation().listen_to(
            {.source = &application::Application::instance().input(), .size = size / window().pixel_density()});
        m_graphics->update();
        use(m_settings);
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
        m_game.simulation().overlay().draw(renderer().overlays());
        if (const bool is_locked = m_game.simulation().locks_mouse();
            std::exchange(m_is_mouse_locked, is_locked) != is_locked)
            window().set_relative_mouse_mode(is_locked);
        if (m_game.simulation().wants_to_quit())
            application::Application::instance().quit();
    }
} // namespace star::player
