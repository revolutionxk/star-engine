#include "player_app.hpp"

#include "player_window.hpp"

namespace star::player {
    PlayerApp::PlayerApp(const application::CommandLineArgs& args, application::ApplicationConfig config,
                         runtime::Game game, Guest guest)
        : Application(args, std::move(config)), m_game(std::move(game)), m_guest(std::move(guest)) {}

    bool PlayerApp::on_initialize() {
        return create_window<PlayerWindow>(m_game, m_guest) != nullptr;
    }
} // namespace star::player
