#pragma once

#include <optional>

#include "star/ecs/raycast.hpp"

namespace star::ecs {
    class World;
} // namespace star::ecs

namespace star::resources {
    class ResourceManager;
} // namespace star::resources

namespace star::scene {
    [[nodiscard]] std::optional<ecs::RaycastHit> raycast(const ecs::World& world,
                                                         const resources::ResourceManager& resources, const Ray& ray,
                                                         const ecs::RaycastOptions& options = {});
} // namespace star::scene
