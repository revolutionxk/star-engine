#pragma once

#include "star/core/types.hpp"

namespace star::ecs {
    class World;
} // namespace star::ecs

namespace star::resources {
    class ResourceManager;
} // namespace star::resources

namespace star::animation {
    void update(ecs::World& world, const resources::ResourceManager& resources, f32 delta_time);
} // namespace star::animation
