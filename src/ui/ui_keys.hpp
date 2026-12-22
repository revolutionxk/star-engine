#pragma once

#include <RmlUi/Core/Input.h>

#include "star/platform/input/input.hpp"

namespace star::ui {
    [[nodiscard]] Rml::Input::KeyIdentifier rml_key(platform::KeyCode key);
    [[nodiscard]] int rml_button(platform::MouseButton button);
} // namespace star::ui
