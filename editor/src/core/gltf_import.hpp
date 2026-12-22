#pragma once

#include "star/ecs/entity.hpp"

namespace star::scene {
    class Scene;
} // namespace star::scene

namespace star::resources {
    struct ImportedModel;
} // namespace star::resources

namespace star::editor {
    ecs::Entity instantiate_model(scene::Scene& scene, const resources::ImportedModel& model,
                                  const ecs::Entity& parent);
} // namespace star::editor
