#pragma once

#include "star/math/math.hpp"

namespace star::resources {
    class ResourceManager;
} // namespace star::resources

namespace star::rendering {
    class DebugRenderer;
} // namespace star::rendering

namespace star::editor {
    class Selection;

    void draw_entity_gizmos(const Selection& selection, const resources::ResourceManager& resources, const Vector3& eye,
                            rendering::DebugRenderer& debug);
    void draw_selected_bounds(const Selection& selection, const resources::ResourceManager& resources,
                              rendering::DebugRenderer& debug);
} // namespace star::editor
