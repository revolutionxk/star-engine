#pragma once

#include <vector>

#include <flecs.h>

#include "commands/entity_commands.hpp"
#include "star/ecs/components/camera.hpp"
#include "star/ecs/components/transform.hpp"

namespace star::editor {
    inline std::vector<SavedComponent> empty_entity_components() {
        return {{typeid(components::Transform), components::Transform{}}};
    }

    inline std::vector<SavedComponent> camera_components(const flecs::world& world) {
        auto saved = empty_entity_components();
        saved.push_back({typeid(components::Camera), components::Camera{}});
        if (world.count<components::PrimaryCamera>() == 0)
            saved.push_back({typeid(components::PrimaryCamera), TagPresence{}});
        return saved;
    }
} // namespace star::editor
