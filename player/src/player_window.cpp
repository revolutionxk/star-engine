#include "player_window.hpp"

#include "star/rendering/renderer.hpp"
#include "star/resources/resource_manager.hpp"
#include "star/scene/scene_manager.hpp"

namespace star::player {
    PlayerWindow::PlayerWindow(runtime::Game& game) : AppWindow(game.title()), m_game(game) {}

    bool PlayerWindow::on_initialize() {
        m_viewport = std::make_unique<rendering::Viewport>(device());
        renderer().set_active_viewport(m_viewport.get());

        m_scene = scene_manager().create_scene("Game");
        scene_manager().set_active_scene(m_scene->name());
        return m_game.start(*m_scene, resources());
    }

    void PlayerWindow::on_shutdown() {
        renderer().set_active_viewport(nullptr);
        m_viewport.reset();
    }

    void PlayerWindow::on_update(const f32) {
        const auto size = window().size();
        m_viewport->resize(static_cast<u32>(size.x), static_cast<u32>(size.y));
    }

    void PlayerWindow::on_fixed_update(const f32 fixed_dt) {
        m_game.step(*m_scene, fixed_dt);
    }
} // namespace star::player
