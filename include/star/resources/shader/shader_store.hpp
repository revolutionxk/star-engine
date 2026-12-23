#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "star/graphics/shader.hpp"
#include "star/resources/asset_error.hpp"
#include "star/resources/import/shader_compiler.hpp"
#include "star/resources/raw_assets.hpp"

namespace star::resources {
    class ShaderStore {
      public:
        ShaderStore(std::filesystem::path folder, ShaderCompiler compiler);

        [[nodiscard]] static ShaderStore of_project(const std::filesystem::path& root);

        [[nodiscard]] bool has(const std::string& name, const std::string& source,
                               const std::vector<graphics::ShaderLanguage>& languages) const;
        [[nodiscard]] Result<RawShader, AssetError> load(const std::string& name, const std::string& source,
                                                         const std::vector<graphics::ShaderLanguage>& languages) const;

      private:
        [[nodiscard]] std::filesystem::path file_for(const std::string& name, const std::string& source,
                                                     const std::vector<graphics::ShaderLanguage>& languages) const;
        void keep(const std::filesystem::path& file, const RawShader& shader) const;

        std::filesystem::path m_folder;
        ShaderCompiler m_compiler;
        u64 m_library{0};
    };
} // namespace star::resources
