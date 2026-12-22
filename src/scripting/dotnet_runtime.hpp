#pragma once

#include <filesystem>
#include <string>

#include "star/scripting/script_error.hpp"

namespace star::scripting {
    class DotnetRuntime {
      public:
        [[nodiscard]] static Result<DotnetRuntime, ScriptError> start(const std::filesystem::path& managed_folder);

        [[nodiscard]] void* find(const std::string& assembly, const std::string& type, const std::string& method) const;

        [[nodiscard]] const std::filesystem::path& folder() const noexcept {
            return m_folder;
        }

      private:
        std::filesystem::path m_folder;
        void* m_load{nullptr};
    };

    [[nodiscard]] std::filesystem::path find_dotnet(const std::filesystem::path& managed_folder);
} // namespace star::scripting
