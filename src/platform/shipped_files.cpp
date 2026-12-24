#include "star/platform/system.hpp"

namespace star::platform {
    FilePart shipped_file(const std::filesystem::path& path) {
        return path;
    }

    std::vector<ShippedFile> shipped_files(const std::filesystem::path& folder) {
        std::vector<ShippedFile> files;
        std::error_code ec;
        for (const auto& entry : std::filesystem::directory_iterator{folder, ec})
            if (entry.is_regular_file(ec))
                files.push_back({entry.path().filename().string(), entry.path()});
        return files;
    }
} // namespace star::platform
