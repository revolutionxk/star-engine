#pragma once

#include <vector>

#include "star/ecs/entity.hpp"
#include "star/platform/menu.hpp"

namespace star::editor {
    class EditorWindow;

    [[nodiscard]] std::vector<platform::MenuItem> create_menu(EditorWindow& editor, const ecs::Entity& parent);
} // namespace star::editor
