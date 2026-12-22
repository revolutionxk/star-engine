#pragma once

#include <filesystem>
#include <map>
#include <string>

#include "star/core/types.hpp"

namespace star::resources {
    class ResourceManager;
} // namespace star::resources

namespace star::scene {
    class Scene;
} // namespace star::scene

namespace star::editor {
    class PrefabWatcher {
      public:
        void update(const std::filesystem::path& project, scene::Scene& scene, resources::ResourceManager& resources,
                    f32 delta_time);

      private:
        std::map<std::string, std::filesystem::file_time_type> m_seen;
        f32 m_waited{0.0f};
    };
} // namespace star::editor
