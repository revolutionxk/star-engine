#pragma once

#include <filesystem>
#include <string>

#include "star/scripting/script_host.hpp"

namespace star::scripting {
    class DotnetRuntime {
      public:
        [[nodiscard]] static Result<DotnetRuntime, ScriptError> start(const ScriptFolders& folders);

        [[nodiscard]] void* find(const std::string& assembly, const std::string& type, const std::string& method) const;

        [[nodiscard]] const std::filesystem::path& folder() const noexcept {
            return m_folder;
        }

      private:
        std::filesystem::path m_folder;
        void* m_load{nullptr};
        void* m_host{nullptr};
        u32 m_domain{0};
    };

} // namespace star::scripting
