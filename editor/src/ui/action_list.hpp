#pragma once

#include <functional>

#include "properties.hpp"
#include "star/platform/input/game_actions.hpp"

namespace star::editor {
    struct ActionEdit {
        std::function<platform::GameActions&()> actions;
        const platform::Input& input;
        std::function<void()> save;
        std::function<void()> show_again;
    };

    void add_input_actions(PropertyList& list, const ActionEdit& edit);
} // namespace star::editor
