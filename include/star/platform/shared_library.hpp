#pragma once

#include <filesystem>
#include <optional>

namespace star::platform {
    class SharedLibrary {
      public:
        [[nodiscard]] static std::optional<SharedLibrary> load(const std::filesystem::path& file);

        [[nodiscard]] void* find(const char* function) const;

      private:
        explicit SharedLibrary(void* handle) : m_handle(handle) {}

        void* m_handle{nullptr};
    };
} // namespace star::platform
