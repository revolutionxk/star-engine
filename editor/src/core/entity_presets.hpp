#pragma once

#include <vector>

#include "commands/entity_commands.hpp"
#include "star/ecs/components/camera.hpp"
#include "star/ecs/components/transform.hpp"
#include "star/rendering/components/atmosphere.hpp"
#include "star/rendering/components/light.hpp"
#include "star/rendering/components/mesh_renderer.hpp"
#include "star/resources/resource_manager.hpp"
#include "star/ui/components/ui_screen.hpp"

namespace star::editor {
    enum class Shape : u8 {
        Cube,
        Sphere,
        Plane
    };

    inline std::vector<SavedComponent> empty_entity_components() {
        return {{typeid(components::Transform), components::Transform{}}};
    }

    inline std::vector<SavedComponent> camera_components(const ecs::World& world) {
        auto saved = empty_entity_components();
        saved.push_back({typeid(components::Camera), components::Camera{}});
        if (world.count<components::PrimaryCamera>() == 0)
            saved.push_back({typeid(components::PrimaryCamera), TagPresence{}});
        return saved;
    }

    inline std::vector<SavedComponent> point_light_components() {
        return {
            {typeid(components::Transform), components::Transform{.position = {0.0f, 2.0f, 0.0f}}},
            {typeid(components::Light), components::Light{.type = components::Light::Type::Point, .intensity = 5.0f}}};
    }

    inline std::vector<SavedComponent> sky_components() {
        return {{typeid(components::Transform),
                 components::Transform{.rotation = Quaternion::looking_along({-0.4f, -0.8f, -0.45f})}},
                {typeid(components::Atmosphere), components::Atmosphere{}},
                {typeid(components::Light), components::Light{.cast_shadows = true}}};
    }

    inline std::vector<SavedComponent> mesh_components(const resources::ResourceManager& resources, const Shape shape) {
        const auto mesh = shape == Shape::Cube     ? resources.cube_mesh()
                          : shape == Shape::Sphere ? resources.sphere_mesh()
                                                   : resources.plane_mesh();
        auto saved = empty_entity_components();
        saved.push_back({typeid(components::MeshRenderer),
                         components::MeshRenderer{.mesh = mesh, .material = resources.default_material()}});
        return saved;
    }

    inline std::vector<SavedComponent> screen_components() {
        return {{typeid(components::UiScreen), components::UiScreen{}}};
    }
} // namespace star::editor
