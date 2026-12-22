#pragma once

#include <filesystem>
#include <functional>
#include <map>
#include <string>

#include "star/core/types.hpp"
#include "star/resources/asset_error.hpp"

namespace star::resources {
    class ResourceManager;
} // namespace star::resources

namespace star::editor {
    class ShaderWatcher {
      public:
        using Reloaded = std::function<void(const std::string& name, const Result<void, resources::AssetError>&)>;

        ShaderWatcher(resources::ResourceManager& resources, Reloaded reloaded)
            : m_resources(resources), m_reloaded(std::move(reloaded)) {}

        void update(const std::filesystem::path& project, f32 delta_time);

      private:
        resources::ResourceManager& m_resources;
        Reloaded m_reloaded;
        std::map<std::string, std::filesystem::file_time_type> m_seen;
        f32 m_waited{0.0f};
    };
} // namespace star::editor
