#pragma once

#include <string>
#include <vector>

#include "star/ecs/entity.hpp"
#include "star/math/math.hpp"

namespace star::resources {
    class ResourceManager;
    struct Mesh;
} // namespace star::resources

namespace star::scene {
    [[nodiscard]] std::vector<f32> morph_weights(const ecs::Entity& entity, const resources::Mesh& mesh,
                                                 const resources::ResourceManager& resources);
    [[nodiscard]] std::vector<Vector4> morph_offsets(const resources::Mesh& mesh, const std::vector<f32>& weights);
    [[nodiscard]] std::vector<std::string> morph_names(const ecs::Entity& entity,
                                                       const resources::ResourceManager& resources);
} // namespace star::scene
