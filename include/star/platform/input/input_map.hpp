#pragma once

#include <filesystem>
#include <string_view>
#include <vector>

#include "star/platform/input/game_actions.hpp"

namespace star::platform {
    class InputMap {
      public:
        void use(GameActions actions);
        void keep_changes_in(std::filesystem::path file);

        [[nodiscard]] const GameActions& actions() const noexcept {
            return m_actions;
        }

        void rebind(std::string_view action, std::vector<InputBinding> bindings);
        void reset();

      private:
        void read_changes();
        void save_changes() const;

        GameActions m_from_project{standard_actions()};
        GameActions m_actions{m_from_project};
        std::filesystem::path m_file;
    };
} // namespace star::platform
