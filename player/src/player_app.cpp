#include "player_app.hpp"

#include "player_window.hpp"

namespace star::player {
    PlayerApp::PlayerApp(const application::CommandLineArgs& args, application::ApplicationConfig config,
                         runtime::Game game)
        : Application(args, std::move(config)), m_game(std::move(game)) {}

    bool PlayerApp::on_initialize() {
        return create_window<PlayerWindow>(m_game) != nullptr;
    }
} // namespace star::player
