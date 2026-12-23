#pragma once

#include "star/ecs/entity.hpp"
#include "star/physics/components/collider.hpp"

namespace star::editor {
    [[nodiscard]] components::Collider fitted_to_mesh(const ecs::Entity& entity, components::Collider collider,
                                                      const resources::ResourceManager& resources);
    [[nodiscard]] components::Collider first_collider(const ecs::Entity& entity,
                                                      const resources::ResourceManager& resources);
} // namespace star::editor
