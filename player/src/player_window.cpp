#include "player_window.hpp"

#include "star/rendering/renderer.hpp"
#include "star/resources/resource_manager.hpp"
#include "star/scene/scene_manager.hpp"

namespace star::player {
    PlayerWindow::PlayerWindow(runtime::Game& game) : AppWindow(game.title()), m_game(game) {}

    bool PlayerWindow::on_initialize() {
        m_viewport = std::make_unique<rendering::Viewport>(device());
        m_view = renderer().add_view({.viewport = m_viewport.get(), .draw_debug = true});
        m_scene = &scenes().create_scene("Game");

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
        renderer().remove_view(m_view);
        m_viewport.reset();
    }

    void PlayerWindow::on_update(const f32) {
        const auto size = this->size();
        m_viewport->resize(static_cast<u32>(size.x), static_cast<u32>(size.y));
    }

    void PlayerWindow::on_fixed_update(const f32 fixed_dt) {
        m_game.step(*m_scene, fixed_dt);
    }
} // namespace star::player
