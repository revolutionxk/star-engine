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
        using Compiled = std::function<void(const std::string& name, const Result<void, resources::AssetError>& result,
                                            bool is_new)>;

        ShaderWatcher(resources::ResourceManager& resources, Compiled compiled)
            : m_resources(resources), m_compiled(std::move(compiled)) {}

        void update(const std::filesystem::path& project, f32 delta_time);

      private:
        resources::ResourceManager& m_resources;
        Compiled m_compiled;
        std::map<std::string, std::filesystem::file_time_type> m_seen;
        f32 m_waited{0.0f};
    };
} // namespace star::editor
