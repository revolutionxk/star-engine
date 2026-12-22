#pragma once

#include <string>

#include "star/ecs/entity.hpp"
#include "star/ecs/world.hpp"

namespace star::ecs {
    void copy_components(const Entity& from, const Entity& to);
    Entity clone(World& world, const Entity& entity);
    Entity clone(World& world, const Entity& entity, const Entity& parent, const std::string& name = {});
} // namespace star::ecs
