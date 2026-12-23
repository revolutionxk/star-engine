#pragma once

#include "star/resources/mesh/mesh.hpp"

namespace star::physics {
    [[nodiscard]] resources::Mesh hull_of(const resources::Mesh& mesh);
} // namespace star::physics
