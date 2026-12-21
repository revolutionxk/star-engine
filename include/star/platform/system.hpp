#pragma once

#include <filesystem>
#include <string>

namespace star::platform {
    [[nodiscard]] std::filesystem::path base_path();
    [[nodiscard]] std::filesystem::path user_data_path(const std::string& application);

    void show_error(const std::string& title, const std::string& message);
} // namespace star::platform
