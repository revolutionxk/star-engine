#pragma once

#include "star/core/types.hpp"

namespace star::scene {
    class Scene;
} // namespace star::scene

namespace star::resources {
    struct ImportedModel;
} // namespace star::resources

namespace star::editor {
    u64 instantiate_model(const scene::Scene& scene, const resources::ImportedModel& model);
} // namespace star::editor
