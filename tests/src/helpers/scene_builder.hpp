#pragma once

#include "star/math/math.hpp"
#include "star/rendering/render_scene.hpp"
#include "star/resources/resource_manager.hpp"

namespace test {
    using namespace star;

    inline rendering::RenderScene empty_scene() {
        rendering::RenderScene scene;
        scene.name = "Test";
        scene.active = true;
        return scene;
    }

    inline rendering::RenderableSnapshot& add_cube(rendering::RenderScene& scene, resources::ResourceManager& resources,
                                                   const Vector3& position) {
        return scene.renderables.emplace_back(
            rendering::RenderableSnapshot{.model_matrix = Matrix4::translate(position),
                                          .world_position = position,
                                          .mesh = resources.cube_mesh(),
                                          .entity_id = scene.renderables.size() + 1,
                                          .has_bounds = true,
                                          .bounds = resources.get_mesh(resources.cube_mesh())->bounds});
    }

    inline void add_sun(rendering::RenderScene& scene) {
        scene.lights.push_back({.type = rendering::LightSnapshot::Type::Directional,
                                .direction = Vector3{0.3f, -1.0f, 0.2f}.normalized(),
                                .cast_shadows = true});
    }
} // namespace test
