#pragma once

#include "star/ecs/entity.hpp"
#include "star/ecs/world.hpp"

namespace star::ecs {
    Entity clone(World& world, const Entity& entity);
} // namespace star::ecs
