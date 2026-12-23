#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include "star/graphics/shader.hpp"
#include "star/resources/asset_error.hpp"
#include "star/resources/raw_assets.hpp"

namespace star::resources {
    class ShaderCompiler {
      public:
        ShaderCompiler(std::filesystem::path program, std::filesystem::path library, std::filesystem::path scratch);

        [[nodiscard]] static ShaderCompiler beside_the_program();
        [[nodiscard]] static std::vector<graphics::ShaderLanguage> languages_of_this_system();
        [[nodiscard]] static std::vector<ShaderParameter> parameters_of(const std::string& source);
        [[nodiscard]] static ShaderKind kind_of(const std::string& source);
        [[nodiscard]] u64 fingerprint() const;

        [[nodiscard]] Result<RawShader, AssetError>
        compile(const std::string& name, const std::string& source,
                const std::vector<graphics::ShaderLanguage>& languages) const;

      private:
        struct Job;

        [[nodiscard]] std::vector<std::string> arguments_for(const Job& job) const;

        std::filesystem::path m_program;
        std::filesystem::path m_library;
        std::filesystem::path m_scratch;
    };
} // namespace star::resources
