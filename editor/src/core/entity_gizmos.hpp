#pragma once

namespace star::resources {
    class ResourceManager;
} // namespace star::resources

namespace star::scene {
    class Scene;
} // namespace star::scene

namespace star::rendering {
    class DebugRenderer;
} // namespace star::rendering

namespace star::editor {
    class Selection;

    void draw_entity_gizmos(const scene::Scene& scene, const resources::ResourceManager& resources,
                            rendering::DebugRenderer& debug, const Selection& selection);
    void draw_selected_bounds(const Selection& selection, const resources::ResourceManager& resources,
                              rendering::DebugRenderer& debug);
} // namespace star::editor
