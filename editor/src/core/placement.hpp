#pragma once

#include "star/ecs/raycast.hpp"

namespace star::resources {
    class ResourceManager;
} // namespace star::resources

namespace star::editor {
    [[nodiscard]] AABB bounds_of(const ecs::Entity& entity, const resources::ResourceManager& resources);
    [[nodiscard]] ecs::RaycastHit ground_under(const Ray& ray);
    [[nodiscard]] Vector3 resting_place(const ecs::RaycastHit& surface, const AABB& bounds, f32 step);
} // namespace star::editor
