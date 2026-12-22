#pragma once

#include "star/ecs/entity.hpp"

namespace star::scene {
    class Scene;
} // namespace star::scene

namespace star::rendering {
    class DebugRenderer;
} // namespace star::rendering

namespace star::editor {
    void draw_entity_gizmos(const scene::Scene& scene, rendering::DebugRenderer& debug, const ecs::Entity& selected);
} // namespace star::editor
