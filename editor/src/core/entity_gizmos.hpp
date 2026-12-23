#pragma once

#include "star/ecs/entity.hpp"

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
    void draw_entity_gizmos(const scene::Scene& scene, const resources::ResourceManager& resources,
                            rendering::DebugRenderer& debug, const ecs::Entity& selected);
} // namespace star::editor
