#pragma once

#include "guest.hpp"
#include "star/application/application.hpp"
#include "star/runtime/game.hpp"

namespace star::player {
    class PlayerApp final : public application::Application {
      public:
        PlayerApp(const application::CommandLineArgs& args, application::ApplicationConfig config, runtime::Game game,
                  Guest guest);

      protected:
        bool on_initialize() override;

      private:
        runtime::Game m_game;
        Guest m_guest;
    };
} // namespace star::player
